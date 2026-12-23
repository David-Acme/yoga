// Copyright (c) nacar contributors.
//
// This source code is licensed under the MIT license found in the
// LICENSE file in the root directory of this source tree.

//! Lays trees out with `TaffyTree` and prints each box in the format of the
//! Chrome answers: the id, then x, y, width and height of each node, from its
//! parent or from the root.

use std::fmt::Write as _;
use std::io::{BufRead, Write};

use taffy::prelude::*;
use taffy::{Direction, Position};

use crate::measure::{self, Context};
use crate::style::{self, Unsupported};
use crate::tree::{self, Avail, Case, Kind};

/// What the reading of the layout needs of each node.
#[derive(Clone, Copy)]
struct Info {
    element: usize,
    order: i32,
}

struct Built {
    tree: TaffyTree<Context>,
    info: Vec<Option<Info>>,
}

fn slot(id: NodeId) -> usize {
    // A new tree hands out its slots in order, from 1
    (u64::from(id) & 0xffff_ffff) as usize
}

fn build(
    case: &Case,
    built: &mut Built,
    element: usize,
    inherited: Direction,
    out: &mut Vec<(i32, NodeId)>,
) -> Result<(), Unsupported> {
    let e = &case.elements[element];
    let (style, extra) = style::style_of(e, inherited)?;
    let direction = style.direction;
    if extra.contents {
        for &child in &e.children {
            build(case, built, child, direction, out)?;
        }
        return Ok(());
    }
    let mut children = Vec::new();
    for &child in &e.children {
        build(case, built, child, direction, &mut children)?;
    }
    // Taffy has no `order`: it is resolved here, as CSS does it
    children.sort_by_key(|&(order, _)| order);
    let ids: Vec<NodeId> = children.into_iter().map(|(_, id)| id).collect();
    let id = if ids.is_empty() {
        let id = built.tree.new_leaf(style).expect("leaf");
        if let Some(measure) = &e.measure {
            let context = Context {
                measure: measure.clone(),
                vertical: extra.vertical,
            };
            built.tree.set_node_context(id, Some(context)).expect("context");
        }
        id
    } else {
        built.tree.new_with_children(style, &ids).expect("node")
    };
    let info = Info {
        element,
        order: extra.order,
    };
    if built.info.len() <= slot(id) {
        built.info.resize(slot(id) + 1, None);
    }
    built.info[slot(id)] = Some(info);
    out.push((info.order, id));
    Ok(())
}

pub fn space(avail: Avail) -> AvailableSpace {
    match avail {
        Avail::MinContent => AvailableSpace::MinContent,
        Avail::MaxContent => AvailableSpace::MaxContent,
        Avail::Definite(v) => AvailableSpace::Definite(v),
    }
}

/// Math.round of JavaScript, which Chrome's answers were rounded with.
fn round(v: f32) -> f32 {
    (v + 0.5).floor()
}

struct Reader<'a> {
    built: &'a Built,
    case: &'a Case,
    from_root: bool,
    boxes: Vec<[f32; 4]>,
}

impl Reader<'_> {
    /// `parent`, `containing` and `origin` are positions from the page: of the
    /// parent box, of the containing block of absolute boxes and of the box the
    /// answers are relative to.
    fn read(
        &mut self,
        id: NodeId,
        parent: [f32; 2],
        containing: [f32; 2],
        parent_static: bool,
        origin: [f32; 2],
        is_root: bool,
    ) {
        let style = self.built.tree.style(id).expect("style");
        if style.display == Display::None {
            return;
        }
        let layout = self.built.tree.unrounded_layout(id);
        // Taffy gives an absolute box from its containing block, the others
        // from their parent
        let base = if style.position == Position::Absolute && parent_static && !is_root {
            containing
        } else {
            parent
        };
        let at = [base[0] + layout.location.x, base[1] + layout.location.y];
        let element = self.built.info[slot(id)].expect("info").element;
        let e = &self.case.elements[element];
        if let Some(index) = e.index {
            let reference = if self.from_root { [0.0, 0.0] } else { origin };
            let (w, h) = (layout.size.width, layout.size.height);
            self.boxes[index] = if self.case.round {
                [
                    round(at[0]) - round(reference[0]),
                    round(at[1]) - round(reference[1]),
                    round(at[0] + w) - round(at[0]),
                    round(at[1] + h) - round(at[1]),
                ]
            } else {
                [at[0] - reference[0], at[1] - reference[1], w, h]
            };
        }
        let is_static = style.position == Position::Static;
        let containing = if is_static && !is_root { containing } else { at };
        let origin = if e.kind == Kind::Node { at } else { origin };
        for child in self.built.tree.children(id).expect("children") {
            self.read(child, at, containing, is_static && !is_root, origin, false);
        }
    }
}

/// The boxes of one tree, by `data-i`.
pub fn lay_out(case: &Case, from_root: bool) -> Result<Vec<[f32; 4]>, Unsupported> {
    let mut built = Built {
        tree: TaffyTree::new(),
        info: Vec::new(),
    };
    built.tree.disable_rounding();
    let mut roots = Vec::new();
    build(case, &mut built, 0, Direction::Ltr, &mut roots)?;
    let count = case.elements.iter().filter_map(|e| e.index).max();
    let mut reader_boxes = vec![[0.0; 4]; count.map_or(0, |i| i + 1)];
    if let Some(&(_, root)) = roots.first() {
        // The box of the page, which the root sits in as in Chrome
        let page = built
            .tree
            .new_with_children(
                Style {
                    display: Display::Block,
                    ..Default::default()
                },
                &[root],
            )
            .expect("page");
        let available = Size {
            width: space(case.width),
            height: space(case.height),
        };
        built
            .tree
            .compute_layout_with_measure(page, available, |inputs, _, context, style| {
                measure::leaf(inputs, context, style)
            })
            .expect("layout");
        let mut reader = Reader {
            built: &built,
            case,
            from_root,
            boxes: reader_boxes,
        };
        let zero = [0.0, 0.0];
        reader.read(root, zero, zero, false, zero, true);
        reader_boxes = reader.boxes;
    }
    // One row for each node, in the order of data-i: a box of class m has none
    let mut answered = vec![false; reader_boxes.len()];
    for e in &case.elements {
        if let Some(i) = e.index {
            answered[i] = true;
        }
    }
    let mut kept = answered.iter();
    reader_boxes.retain(|_| *kept.next().expect("row"));
    Ok(reader_boxes)
}

pub fn run(input: impl BufRead, from_root: bool) {
    let stdout = std::io::stdout();
    let mut out = std::io::BufWriter::new(stdout.lock());
    for line in input.lines() {
        let line = line.expect("a line");
        let Some(case) = tree::parse_line(&line) else {
            continue;
        };
        let mut text = case.id.clone();
        match std::panic::catch_unwind(|| lay_out(&case, from_root)) {
            Ok(Ok(boxes)) => {
                for value in boxes.iter().flatten() {
                    write!(text, " {value:.4}").expect("string");
                }
            }
            Ok(Err(name)) => write!(text, " !{}", name.replace(' ', "_")).expect("string"),
            Err(_) => text.push_str(" !panic"),
        }
        writeln!(out, "{text}").expect("stdout");
    }
}
