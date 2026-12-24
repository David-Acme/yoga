// Copyright (c) nacar contributors.
//
// This source code is licensed under the MIT license found in the
// LICENSE file in the root directory of this source tree.

//! One operation on one tree, counted, as `yoga-trees speed` in Speed.h does
//! it: the same operations with the same values.

use std::fmt::Write as _;

use taffy::prelude::*;

use crate::boxes::{self, Built, Laid};
use crate::counters::{self, Counters};
use crate::low::Low;
use crate::measure::Context;
use crate::style::Unsupported;
use crate::tree::{self, Case, Element, Measure};

/// A tree under test: `TaffyTree`, or our own over the low-level traits.
pub trait Subject: Laid + Sized {
    fn prepare(case: &Case) -> Result<Self, Unsupported>;
    /// The node of an element that has a box.
    fn node_of(&self, element: usize) -> NodeId;
    fn disable_rounding(&mut self);
    fn compute(&mut self, case: &Case);
    fn set_style(&mut self, id: NodeId, style: Style);
    /// The text of a measured leaf, marked dirty as it is changed.
    fn edit_text(&mut self, id: NodeId, edit: fn(&mut Context));
    fn boxes(&self, case: &Case) -> Vec<[f32; 4]>;
}

impl Subject for Built {
    fn prepare(case: &Case) -> Result<Self, Unsupported> {
        boxes::prepare(case, false)
    }

    fn node_of(&self, element: usize) -> NodeId {
        self.nodes[element].expect("a box")
    }

    fn disable_rounding(&mut self) {
        self.tree.disable_rounding();
    }

    fn compute(&mut self, case: &Case) {
        boxes::compute(case, self);
    }

    fn set_style(&mut self, id: NodeId, style: Style) {
        self.tree.set_style(id, style).expect("style");
    }

    fn edit_text(&mut self, id: NodeId, edit: fn(&mut Context)) {
        edit(self.tree.get_node_context_mut(id).expect("a text"));
        self.tree.mark_dirty(id).expect("mark");
    }

    fn boxes(&self, case: &Case) -> Vec<[f32; 4]> {
        boxes::read(case, self, self.root, false)
    }
}

impl Subject for Low {
    fn prepare(case: &Case) -> Result<Self, Unsupported> {
        Low::prepare(case)
    }

    fn node_of(&self, element: usize) -> NodeId {
        NodeId::from(element)
    }

    fn disable_rounding(&mut self) {
        Low::disable_rounding(self);
    }

    fn compute(&mut self, case: &Case) {
        Low::compute(
            self,
            Size {
                width: boxes::space(case.width),
                height: boxes::space(case.height),
            },
        );
    }

    fn set_style(&mut self, id: NodeId, style: Style) {
        Low::set_style(self, id, style);
    }

    fn edit_text(&mut self, id: NodeId, edit: fn(&mut Context)) {
        edit(self.context_mut(id).expect("a text"));
        self.mark_dirty(id);
    }

    fn boxes(&self, case: &Case) -> Vec<[f32; 4]> {
        boxes::read(case, self, self.root, false)
    }
}

/// What `leaf-size` does to a text: 40 characters more.
fn grow(context: &mut Context) {
    if let Measure::Chars(count) = &mut context.measure {
        *count += 40;
    }
}

/// The last value the element's CSS gives the property, if it is in px.
fn points(e: &Element, property: &str, otherwise: f32) -> f32 {
    e.css
        .iter()
        .rev()
        .find(|(name, _)| name == property)
        .and_then(|(_, value)| value.strip_suffix("px")?.parse().ok())
        .unwrap_or(otherwise)
}

/// What one operation changes before the layout that is counted.
struct Change {
    operation: String,
    /// The marked leaf, its new height and whether it is a text.
    leaf: Option<(NodeId, f32, bool)>,
    root: NodeId,
    width: f32,
}

impl Change {
    fn new(operation: &str, case: &Case, built: &impl Subject) -> Self {
        let leaf = case.elements.iter().position(|e| e.mid).map(|i| {
            let e = &case.elements[i];
            (
                built.node_of(i),
                points(e, "height", 20.0) + 6.0,
                e.measure.is_some(),
            )
        });
        assert!(
            leaf.is_some() || !operation.starts_with("leaf-"),
            "the tree marks no leaf with data-mid"
        );
        let width = points(&case.elements[0], "width", 0.0);
        Self {
            operation: operation.to_string(),
            leaf,
            root: built.node_of(0),
            width: if width > 0.0 { width * 0.8 } else { 864.0 },
        }
    }

    fn apply(&self, built: &mut impl Subject) {
        match (self.operation.as_str(), self.leaf) {
            ("leaf-size", Some((leaf, _, true))) => built.edit_text(leaf, grow),
            ("leaf-size", Some((leaf, height, false))) => {
                let mut style = built.style(leaf).clone();
                style.size.height = length(height);
                built.set_style(leaf, style);
            }
            ("leaf-style", Some((leaf, ..))) => {
                let mut style = built.style(leaf).clone();
                style.inset.left = length(3.0);
                built.set_style(leaf, style);
            }
            ("root-resize", _) => {
                let mut style = built.style(self.root).clone();
                style.size.width = length(self.width);
                built.set_style(self.root, style);
            }
            _ => {}
        }
    }
}

/// With repetitions, prints the counts of the repetition at the lower quartile
/// of cycles, with rounding on as a new `TaffyTree` has it. With none, prints
/// the boxes after the operation, without rounding.
pub fn run<T: Subject>(operation: &str, repetitions: usize, path: &str) {
    let text = std::fs::read_to_string(path).expect("the file of trees");
    let case = tree::parse_line(text.lines().next().unwrap_or_default()).expect("a tree");
    // The heap the tree holds, as Memory.cpp of the benchmark counts it
    if operation == "memory" {
        let empty = counters::heap_in_use();
        let mut built = match T::prepare(&case) {
            Ok(built) => built,
            Err(name) => return println!("{} !{}", case.id, name.replace(' ', "_")),
        };
        let made = counters::heap_in_use();
        built.compute(&case);
        return println!(
            "nodes={} after_build={} after_layout={}",
            case.elements.len(),
            made - empty,
            counters::heap_in_use() - empty
        );
    }
    let mut counters = Counters::new();
    let mut runs = Vec::new();
    for _ in 0..repetitions.max(1) {
        let mut built = match T::prepare(&case) {
            Ok(built) => built,
            Err(name) => return println!("{} !{}", case.id, name.replace(' ', "_")),
        };
        if repetitions == 0 {
            built.disable_rounding();
        }
        let change = Change::new(operation, &case, &built);
        if operation != "full" {
            built.compute(&case);
        }
        let before = counters::allocated();
        counters.start();
        change.apply(&mut built);
        built.compute(&case);
        let counts = counters.stop();
        let after = counters::allocated();
        if repetitions == 0 {
            let mut out = case.id.clone();
            for value in built.boxes(&case).iter().flatten() {
                write!(out, " {value:.4}").expect("string");
            }
            return println!("{out}");
        }
        if let Some((cycles, instructions)) = counts {
            runs.push((cycles, instructions, after.0 - before.0, after.1 - before.1));
        }
    }
    assert!(
        !runs.is_empty(),
        "the counters were never on the CPU for a whole run"
    );
    runs.sort_unstable();
    let (cycles, instructions, allocations, bytes) = runs[runs.len() / 4];
    println!(
        "cycles={cycles} instructions={instructions} allocations={allocations} bytes={bytes}"
    );
}
