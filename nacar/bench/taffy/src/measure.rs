// Copyright (c) nacar contributors.
//
// This source code is licensed under the MIT license found in the
// LICENSE file in the root directory of this source tree.

//! The measured leaves, written twice with the same arithmetic: here and in
//! yoga.cpp. `words` is the measure function of the automatic minimum trees,
//! `ahem` that of Taffy's own fixtures.

use taffy::prelude::*;
use taffy::{Baselines, LayoutInput, LayoutOutput, ResolveOrZero, compute_leaf_layout};

use crate::tree::Measure;

#[derive(Clone)]
pub struct Context {
    pub measure: Measure,
    pub vertical: bool,
}

pub fn size_of(
    context: &Context,
    known: Size<Option<f32>>,
    available: Size<AvailableSpace>,
) -> Size<f32> {
    match &context.measure {
        Measure::Words(count) => {
            let full = 10.0 * *count as f32;
            let width = known.width.unwrap_or(match available.width {
                AvailableSpace::MinContent => 10.0,
                AvailableSpace::MaxContent => full,
                AvailableSpace::Definite(w) if w < full => w.max(10.0),
                AvailableSpace::Definite(_) => full,
            });
            let per = (((width + 0.001) / 10.0) as u32).max(1);
            Size {
                width,
                height: known.height.unwrap_or(10.0 * count.div_ceil(per) as f32),
            }
        }
        Measure::Ahem { size, line, text } => {
            let (inline_known, block_known) = if context.vertical {
                (known.height, known.width)
            } else {
                (known.width, known.height)
            };
            let inline_space = if context.vertical {
                available.height
            } else {
                available.width
            };
            let segments: Vec<usize> = text.split('\u{200B}').map(|s| s.chars().count()).collect();
            let longest = segments.iter().copied().max().unwrap_or(0) as f32 * size;
            let all = segments.iter().sum::<usize>() as f32 * size;
            let inline = inline_known
                .unwrap_or(match inline_space {
                    AvailableSpace::MinContent => longest,
                    AvailableSpace::MaxContent => all,
                    AvailableSpace::Definite(space) => space.min(all),
                })
                .max(longest);
            let block = block_known.unwrap_or_else(|| {
                let per_line = (inline / size).floor() as usize;
                let (mut lines, mut used) = (1, 0);
                for segment in &segments {
                    if used + segment > per_line {
                        if used > 0 {
                            lines += 1;
                        }
                        used = *segment;
                    } else {
                        used += segment;
                    }
                }
                lines as f32 * line
            });
            if context.vertical {
                Size {
                    width: block,
                    height: inline,
                }
            } else {
                Size {
                    width: inline,
                    height: block,
                }
            }
        }
    }
}

/// Lays out a leaf: what `TaffyTree::compute_layout_with_measure` calls.
pub fn leaf(inputs: LayoutInput, context: Option<&mut Context>, style: &Style) -> LayoutOutput {
    let text = match context.as_deref() {
        Some(Context {
            measure: Measure::Ahem { size, line, .. },
            vertical: false,
        }) => Some((*size, *line)),
        _ => None,
    };
    let mut output = compute_leaf_layout(
        inputs,
        style,
        |_, _| 0.0,
        |known, available| match &context {
            Some(context) => size_of(context, known, available),
            None => known.map(|d| d.unwrap_or(0.0)),
        },
    );
    // Ahem has an ascent of 0.8 em, in the middle of its line
    if let Some((size, line)) = text {
        let padding = style
            .padding
            .resolve_or_zero(inputs.parent_size.width, |_, _| 0.0);
        let border = style
            .border
            .resolve_or_zero(inputs.parent_size.width, |_, _| 0.0);
        let half = (line - size) / 2.0;
        let first = padding.top + border.top + half + 0.8 * size;
        let last = output.size.height - padding.bottom - border.bottom - half - 0.2 * size;
        output.baselines = Baselines {
            first: Some(first),
            last: Some(last.max(first)),
        };
    }
    output
}
