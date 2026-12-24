// Copyright (c) nacar contributors.
//
// This source code is licensed under the MIT license found in the
// LICENSE file in the root directory of this source tree.

//! The measured leaves, written twice with the same arithmetic: here and in
//! Trees.h. `words` is the measure function of the automatic minimum trees,
//! `chars` that of Scenarios.cpp, `ahem` that of Taffy's own fixtures.

use taffy::prelude::*;
use taffy::{Baselines, LayoutInput, LayoutOutput, ResolveOrZero, compute_leaf_layout};

use crate::tree::Measure;

#[derive(Clone)]
pub struct Context {
    pub measure: Measure,
    pub vertical: bool,
    /// `flex-direction: column`, which Yoga's measure function asks about.
    pub column: bool,
}

/// `calculateHeight` of Yoga's tests: words of 10 a character on lines of 10.
fn intrinsic_height(text: &str, width: f32) -> f32 {
    if 10.0 * text.len() as f32 <= width {
        return 10.0;
    }
    let (mut lines, mut used) = (1.0f32, 0.0f32);
    // As `getline` splits: no word after a last space
    for word in text.split_terminator(' ') {
        let length = 10.0 * word.len() as f32;
        if length > width {
            if used > 0.0 {
                lines += 1.0;
            }
            lines += 1.0;
            used = 0.0;
        } else if used + length <= width {
            used += length + 10.0;
        } else {
            lines += 1.0;
            used = length + 10.0;
        }
    }
    10.0 * if used == 0.0 { lines - 1.0 } else { lines }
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
        Measure::Blocks { full, longest, .. } => {
            let width = known.width.unwrap_or(match available.width {
                AvailableSpace::MinContent => *longest,
                AvailableSpace::MaxContent => *full,
                AvailableSpace::Definite(w) => w.min(*full),
            });
            Size {
                width,
                height: known.height.unwrap_or(if width < *full { 20.0 } else { 10.0 }),
            }
        }
        Measure::Chars(count) => {
            // Min content is what Yoga asks for with at most 0
            let natural = 7.0 * *count as f32;
            let (width, asked) = match (known.width, available.width) {
                (Some(w), _) => (w, Some(w)),
                (None, AvailableSpace::MaxContent) => (natural, None),
                (None, AvailableSpace::MinContent) => (0.0, Some(0.0)),
                (None, AvailableSpace::Definite(w)) => (w.min(natural), Some(w)),
            };
            let lines = asked.map_or(1.0, |w: f32| (natural / w.max(7.0)).ceil().max(1.0));
            Size {
                width,
                height: known.height.unwrap_or(18.0 * lines),
            }
        }
        Measure::Intrinsic(text) => {
            let full = 10.0 * text.len() as f32;
            let longest = 10.0 * text.split(' ').map(str::len).max().unwrap_or(0) as f32;
            let width = known.width.unwrap_or(match available.width {
                AvailableSpace::MinContent => longest,
                AvailableSpace::MaxContent => full,
                AvailableSpace::Definite(w) => w.min(full),
            });
            let line = if context.column {
                width
            } else {
                width.max(longest)
            };
            Size {
                width,
                height: known.height.unwrap_or_else(|| intrinsic_height(text, line)),
            }
        }
        Measure::Image { width, height } => {
            // Its natural size, or its ratio against a side that is given
            let ratio = width / height;
            Size {
                width: known.width.unwrap_or(known.height.map_or(*width, |h| h * ratio)),
                height: known.height.unwrap_or(known.width.map_or(*height, |w| w / ratio)),
            }
        }
        Measure::Text { line, words, .. } => {
            let (mut longest, mut all, mut used) = (0f32, 0f32, 0f32);
            for (i, (space, width)) in words.iter().enumerate() {
                longest = longest.max(*width);
                used = match space {
                    Some(space) if i > 0 => used + space + width,
                    _ => *width,
                };
                all = all.max(used);
            }
            let width = known.width.unwrap_or(match available.width {
                AvailableSpace::MinContent => longest,
                AvailableSpace::MaxContent => all,
                AvailableSpace::Definite(w) => w.min(all).max(longest),
            });
            let (mut lines, mut used) = (1.0, words[0].1);
            for (space, word) in &words[1..] {
                match space {
                    Some(space) if used + space + word <= width + 1.0 / 64.0 => {
                        used += space + word;
                    }
                    _ => {
                        lines += 1.0;
                        used = *word;
                    }
                }
            }
            Size { width, height: known.height.unwrap_or(lines * line) }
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
            ..
        }) => Some(((line - size) / 2.0 + 0.8 * size, (line - size) / 2.0 + 0.2 * size)),
        Some(Context { measure: Measure::Text { line, ascent, .. }, .. }) => {
            Some((*ascent, line - ascent))
        }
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
    if let Some((above, below)) = text {
        let padding = style
            .padding
            .resolve_or_zero(inputs.parent_size.width, |_, _| 0.0);
        let border = style
            .border
            .resolve_or_zero(inputs.parent_size.width, |_, _| 0.0);
        let first = padding.top + border.top + above;
        let last = output.size.height - padding.bottom - border.bottom - below;
        output.baselines = Baselines {
            first: Some(first),
            last: Some(last.max(first)),
        };
    }
    output
}
