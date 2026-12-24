// Copyright (c) nacar contributors.
//
// This source code is licensed under the MIT license found in the
// LICENSE file in the root directory of this source tree.

//! CSS declarations to a Taffy style, with Taffy's own parsers. A property or
//! a value that Taffy cannot express is an error that names it: nothing is
//! skipped in silence.

use std::str::FromStr;

use taffy::prelude::*;
use taffy::{
    Clear, Contain, Direction, FitTolerance, Float, GridLanesDirection, GridTemplateArea,
    GridTemplateAreas, GridTemplateTracks, Overflow, TextAlign,
};

use crate::tree::{Element, Kind};

/// The property or value that Taffy does not have.
pub type Unsupported = String;

/// What a tree's element says about itself beside its style.
pub struct Extra {
    pub order: i32,
    pub contents: bool,
    /// Vertical text: only a measured leaf may have it.
    pub vertical: bool,
    pub column: bool,
}

/// Declarations that change no box of these trees.
pub fn paints_only(property: &str) -> bool {
    matches!(
        property,
        "color" | "z-index" | "opacity" | "visibility" | "vertical-align"
    ) || property.starts_with("background")
        || property.starts_with("outline")
        || property.starts_with("font")
        || property == "line-height"
        || property.starts_with("border-image")
        || (property.starts_with("border")
            && (property.ends_with("-color") || property.ends_with("-style")))
}

fn value<T: FromStr>(property: &str, text: &str) -> Result<T, Unsupported> {
    text.parse().map_err(|_| format!("{property}:{text}"))
}

fn number(property: &str, text: &str) -> Result<f32, Unsupported> {
    value(property, text)
}

/// `1px`, `1px 2px`, up to four, in the order of CSS.
fn four<T: FromStr + Copy>(property: &str, text: &str) -> Result<Rect<T>, Unsupported> {
    let values = text
        .split_whitespace()
        .map(|v| value::<T>(property, zero_px(v)))
        .collect::<Result<Vec<_>, _>>()?;
    let at = |i: usize| values[i.min(values.len() - 1)];
    let (top, right) = (at(0), at(1));
    let bottom = values.get(2).copied().unwrap_or(top);
    let left = values.get(3).copied().unwrap_or(right);
    Ok(Rect {
        left,
        right,
        top,
        bottom,
    })
}

/// CSS allows a bare `0` where Taffy's parser wants a unit.
fn zero_px(text: &str) -> &str {
    if text == "0" { "0px" } else { text }
}

fn length<T: FromStr>(property: &str, text: &str) -> Result<T, Unsupported> {
    value(property, zero_px(text))
}

fn aspect_ratio(text: &str) -> Result<Option<f32>, Unsupported> {
    let text = text.strip_prefix("auto").unwrap_or(text).trim();
    if text.is_empty() {
        return Ok(None);
    }
    let ratio = match text.split_once('/') {
        Some((w, h)) => {
            number("aspect-ratio", w.trim())? / number("aspect-ratio", h.trim())?
        }
        None => number("aspect-ratio", text)?,
    };
    Ok((ratio.is_finite() && ratio > 0.0).then_some(ratio))
}

/// `"a b" "c d"`: each quoted string a row.
fn areas(text: &str) -> Result<Option<GridTemplateAreas<String>>, Unsupported> {
    let bad = || format!("grid-template-areas:{text}");
    if text == "none" {
        return Ok(None);
    }
    let rows: Vec<Vec<&str>> = text
        .split(['"', '\''])
        .skip(1)
        .step_by(2)
        .map(|row| row.split_whitespace().collect())
        .collect();
    let columns = rows.first().ok_or_else(bad)?.len();
    let mut found: Vec<GridTemplateArea<String>> = Vec::new();
    for (row, cells) in rows.iter().enumerate() {
        if cells.len() != columns {
            return Err(bad());
        }
        for (column, &name) in cells.iter().enumerate() {
            if name.chars().all(|c| c == '.') {
                continue;
            }
            let (row, column) = (row as u16 + 1, column as u16 + 1);
            match found.iter_mut().find(|area| area.name == name) {
                Some(area) => {
                    area.row_end = area.row_end.max(row + 1);
                    area.column_end = area.column_end.max(column + 1);
                }
                None => found.push(GridTemplateArea {
                    name: name.to_string(),
                    row_start: row,
                    row_end: row + 1,
                    column_start: column,
                    column_end: column + 1,
                }),
            }
        }
    }
    Ok(Some(GridTemplateAreas {
        areas: found.into_iter().collect(),
        row_count: rows.len() as u16,
        column_count: columns as u16,
    }))
}

pub fn direction_of(element: &Element, inherited: Direction) -> Result<Direction, Unsupported> {
    match element.css.iter().rev().find(|(k, _)| k == "direction") {
        Some((k, v)) => value(k, v),
        None => Ok(inherited),
    }
}

pub fn style_of(element: &Element, inherited: Direction) -> Result<(Style, Extra), Unsupported> {
    let mut s = Style {
        direction: direction_of(element, inherited)?,
        ..Default::default()
    };
    // The page's stylesheet: .n { display: flex; box-sizing: border-box;
    // position: relative }
    if element.kind == Kind::Node {
        s.display = Display::Flex;
        s.box_sizing = BoxSizing::BorderBox;
        s.position = Position::Relative;
    } else {
        s.display = Display::Block;
        s.box_sizing = BoxSizing::ContentBox;
        s.position = Position::Static;
    }
    s.item_is_replaced = matches!(element.measure, Some(crate::tree::Measure::Image { .. }));
    let mut extra = Extra {
        order: 0,
        contents: element.kind == Kind::Contents,
        vertical: false,
        column: false,
    };
    let rtl = s.direction == Direction::Rtl;
    for (property, text) in &element.css {
        let (k, v) = (property.as_str(), text.as_str());
        match k {
            "direction" => {}
            "display" => match v {
                "contents" => extra.contents = true,
                _ => s.display = value(k, v)?,
            },
            "position" => s.position = value(k, v)?,
            "box-sizing" => s.box_sizing = value(k, v)?,
            "width" => s.size.width = length(k, v)?,
            "height" => s.size.height = length(k, v)?,
            "min-width" => s.min_size.width = length(k, v)?,
            "min-height" => s.min_size.height = length(k, v)?,
            "max-width" => s.max_size.width = length(k, if v == "none" { "auto" } else { v })?,
            "max-height" => s.max_size.height = length(k, if v == "none" { "auto" } else { v })?,
            "flex-basis" => s.flex_basis = length(k, v)?,
            "flex-grow" => s.flex_grow = number(k, v)?,
            "flex-shrink" => s.flex_shrink = number(k, v)?,
            "flex" => {
                (s.flex_grow, s.flex_shrink, s.flex_basis) = match v {
                    "none" => (0.0, 0.0, Dimension::auto()),
                    "auto" => (1.0, 1.0, Dimension::auto()),
                    _ => {
                        let parts: Vec<&str> = v.split_whitespace().collect();
                        match parts[..] {
                            [g, sh, basis] => {
                                (number(k, g)?, number(k, sh)?, length(k, basis)?)
                            }
                            [g] => (number(k, g)?, 1.0, Dimension::percent(0.0)),
                            _ => return Err(format!("{k}:{v}")),
                        }
                    }
                }
            }
            "flex-direction" => s.flex_direction = value(k, v)?,
            "flex-wrap" => s.flex_wrap = value(k, v)?,
            "flex-line-count" => s.flex_line_count = value(k, v)?,
            "align-items" => s.align_items = value(k, v)?,
            "align-self" => {
                s.align_self = if v == "auto" { None } else { Some(value(k, v)?) }
            }
            "align-content" => s.align_content = value(k, v)?,
            "justify-content" => s.justify_content = value(k, v)?,
            "justify-items" => {
                s.justify_items = value(k, if v == "legacy" { "normal" } else { v })?
            }
            "justify-self" => {
                s.justify_self = if v == "auto" { None } else { Some(value(k, v)?) }
            }
            "order" => extra.order = value(k, v)?,
            "margin" => s.margin = four(k, v)?,
            "margin-left" => s.margin.left = length(k, v)?,
            "margin-right" => s.margin.right = length(k, v)?,
            "margin-top" => s.margin.top = length(k, v)?,
            "margin-bottom" => s.margin.bottom = length(k, v)?,
            "margin-inline-start" if rtl => s.margin.right = length(k, v)?,
            "margin-inline-start" => s.margin.left = length(k, v)?,
            "margin-inline-end" if rtl => s.margin.left = length(k, v)?,
            "margin-inline-end" => s.margin.right = length(k, v)?,
            "padding" => s.padding = four(k, v)?,
            "padding-left" => s.padding.left = length(k, v)?,
            "padding-right" => s.padding.right = length(k, v)?,
            "padding-top" => s.padding.top = length(k, v)?,
            "padding-bottom" => s.padding.bottom = length(k, v)?,
            // Only ever `0 solid`: the widths follow
            "border" if v.starts_with("0 ") || v.starts_with("0px ") => {}
            "border-width" => s.border = four(k, v)?,
            "border-left-width" => s.border.left = length(k, v)?,
            "border-right-width" => s.border.right = length(k, v)?,
            "border-top-width" => s.border.top = length(k, v)?,
            "border-bottom-width" => s.border.bottom = length(k, v)?,
            "gap" => {
                let mut parts = v.split_whitespace();
                let row = parts.next().unwrap_or_default();
                let column = parts.next().unwrap_or(row);
                s.gap.height = length(k, if row == "normal" { "0px" } else { row })?;
                s.gap.width = length(k, if column == "normal" { "0px" } else { column })?;
            }
            "column-gap" => s.gap.width = length(k, if v == "normal" { "0px" } else { v })?,
            "row-gap" => s.gap.height = length(k, if v == "normal" { "0px" } else { v })?,
            "aspect-ratio" => s.aspect_ratio = aspect_ratio(v)?,
            "overflow" => {
                let mut parts = v.split_whitespace();
                let x: Overflow = value(k, parts.next().unwrap_or_default())?;
                let y = parts.next().map_or(Ok(x), |y| value(k, y))?;
                s.overflow = taffy::Point { x, y };
            }
            "overflow-x" => s.overflow.x = value(k, v)?,
            "overflow-y" => s.overflow.y = value(k, v)?,
            "scrollbar-width" => {
                s.scrollbar_width = if v == "none" { 0.0 } else { number(k, v)? }
            }
            "left" => s.inset.left = length(k, v)?,
            "right" => s.inset.right = length(k, v)?,
            "top" => s.inset.top = length(k, v)?,
            "bottom" => s.inset.bottom = length(k, v)?,
            "grid-template-columns" => {
                let tracks: GridTemplateTracks<String, _> = value(k, v)?;
                s.grid_template_columns = tracks.tracks.into_iter().collect();
                s.grid_template_column_names =
                    tracks.line_names.into_iter().map(|l| l.into_iter().collect()).collect();
            }
            "grid-template-rows" => {
                let tracks: GridTemplateTracks<String, _> = value(k, v)?;
                s.grid_template_rows = tracks.tracks.into_iter().collect();
                s.grid_template_row_names =
                    tracks.line_names.into_iter().map(|l| l.into_iter().collect()).collect();
            }
            "grid-auto-columns" => {
                s.grid_auto_columns = value::<taffy::GridAutoTracks>(k, v)?.0
            }
            "grid-auto-rows" => s.grid_auto_rows = value::<taffy::GridAutoTracks>(k, v)?.0,
            "grid-auto-flow" => s.grid_auto_flow = value(k, v)?,
            "grid-row-start" => s.grid_row.start = value(k, v)?,
            "grid-row-end" => s.grid_row.end = value(k, v)?,
            "grid-column-start" => s.grid_column.start = value(k, v)?,
            "grid-column-end" => s.grid_column.end = value(k, v)?,
            // One name: the area's lines on all four sides
            "grid-area" if !v.contains('/') => {
                s.grid_row.start = value(k, v)?;
                s.grid_row.end = value(k, v)?;
                s.grid_column.start = value(k, v)?;
                s.grid_column.end = value(k, v)?;
            }
            "grid-row" | "grid-column" => {
                let (start, end) = v.split_once('/').unwrap_or((v, "auto"));
                let line = if k == "grid-row" {
                    &mut s.grid_row
                } else {
                    &mut s.grid_column
                };
                line.start = value(k, start.trim())?;
                line.end = value(k, end.trim())?;
            }
            "grid-template-areas" => s.grid_template_areas = areas(v)?,
            "grid-lanes-direction" => {
                s.grid_lanes_direction = value::<GridLanesDirection>(k, v)?
            }
            "fit-tolerance" | "flow-tolerance" => {
                s.fit_tolerance = FitTolerance(length(k, v)?)
            }
            "text-align" => s.text_align = value::<TextAlign>(k, v)?,
            "float" => s.float = value::<Float>(k, v)?,
            "clear" => s.clear = value::<Clear>(k, v)?,
            "contain" => s.contain = value::<Contain>(k, v)?,
            "writing-mode" if element.measure.is_some() => {
                extra.vertical = v.contains("vertical")
            }
            "writing-mode" if v == "horizontal-tb" => {}
            _ if paints_only(k) => {}
            _ => return Err(k.to_string()),
        }
    }
    extra.column = s.flex_direction == FlexDirection::Column;
    Ok((s, extra))
}
