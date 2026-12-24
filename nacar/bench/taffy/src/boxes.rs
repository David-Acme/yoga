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
use crate::style::{self, Extra, Unsupported};
use crate::tree::{self, Avail, Case, Kind};

pub struct Built {
    pub tree: TaffyTree<Context>,
    /// The element of each node, by its slot.
    info: Vec<usize>,
    /// The node of each element that has a box.
    pub nodes: Vec<Option<NodeId>>,
    /// The box that is laid out: the page, or the root element.
    pub top: Option<NodeId>,
    pub root: Option<NodeId>,
}

fn slot(id: NodeId) -> usize {
    // A new tree hands out its slots in order, from 1
    (u64::from(id) & 0xffff_ffff) as usize
}

/// Walks the elements of a case and makes a node for each that has a box, the
/// children first: `display: contents` flattened and `order` resolved, both as
/// CSS does it. `make` gets the element, its style and its children.
pub fn build(
    case: &Case,
    element: usize,
    inherited: Direction,
    out: &mut Vec<(i32, NodeId)>,
    make: &mut impl FnMut(usize, Style, &Extra, &[NodeId]) -> NodeId,
) -> Result<(), Unsupported> {
    let e = &case.elements[element];
    let (style, extra) = style::style_of(e, inherited)?;
    let direction = style.direction;
    if extra.contents {
        for &child in &e.children {
            build(case, child, direction, out, make)?;
        }
        return Ok(());
    }
    let mut children = Vec::new();
    for &child in &e.children {
        build(case, child, direction, &mut children, make)?;
    }
    // Taffy has no `order`
    children.sort_by_key(|&(order, _)| order);
    let ids: Vec<NodeId> = children.into_iter().map(|(_, id)| id).collect();
    out.push((extra.order, make(element, style, &extra, &ids)));
    Ok(())
}

/// What the measure function of an element's leaf reads.
pub fn context_of(case: &Case, element: usize, extra: &Extra) -> Option<Context> {
    let measure = case.elements[element].measure.clone()?;
    Some(Context {
        measure,
        vertical: extra.vertical,
        column: extra.column,
    })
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

/// A tree that has been laid out, as the reading of the boxes sees it.
pub trait Laid {
    fn style(&self, id: NodeId) -> &Style;
    fn unrounded(&self, id: NodeId) -> &Layout;
    fn kids(&self, id: NodeId) -> Vec<NodeId>;
    fn element(&self, id: NodeId) -> usize;
}

impl Laid for Built {
    fn style(&self, id: NodeId) -> &Style {
        self.tree.style(id).expect("style")
    }

    fn unrounded(&self, id: NodeId) -> &Layout {
        self.tree.unrounded_layout(id)
    }

    fn kids(&self, id: NodeId) -> Vec<NodeId> {
        self.tree.children(id).expect("children")
    }

    fn element(&self, id: NodeId) -> usize {
        self.info[slot(id)]
    }
}

struct Reader<'a, T: Laid> {
    built: &'a T,
    case: &'a Case,
    from_root: bool,
    boxes: Vec<[f32; 4]>,
}

impl<T: Laid> Reader<'_, T> {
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
        let style = self.built.style(id);
        if style.display == Display::None {
            return;
        }
        let layout = self.built.unrounded(id);
        // Taffy gives an absolute box from its containing block, the others
        // from their parent
        let base = if style.position == Position::Absolute && parent_static && !is_root {
            containing
        } else {
            parent
        };
        let at = [base[0] + layout.location.x, base[1] + layout.location.y];
        let element = self.built.element(id);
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
        for child in self.built.kids(id) {
            self.read(child, at, containing, is_static && !is_root, origin, false);
        }
    }
}

/// The tree of one case, not yet laid out.
///
/// `TaffyTree` measures every node without children as a leaf, whatever its
/// `display` is, so an empty grid with tracks has no size. With
/// `own_algorithm` such a box holds a child of `display: none`, which sends it
/// to the algorithm of its `display`, or to block layout if it states none.
pub fn prepare(case: &Case, own_algorithm: bool) -> Result<Built, Unsupported> {
    let mut tree = TaffyTree::new();
    let mut info = Vec::new();
    let mut nodes = vec![None; case.elements.len()];
    let mut roots = Vec::new();
    let mut make = |element: usize, style: Style, extra: &Extra, children: &[NodeId]| {
        let mut style = style;
        let context = children
            .is_empty()
            .then(|| context_of(case, element, extra))
            .flatten();
        let mut hidden = Vec::new();
        if own_algorithm
            && children.is_empty()
            && context.is_none()
            && style.display != Display::None
        {
            let css = &case.elements[element].css;
            if !css.iter().any(|(property, _)| property == "display") {
                style.display = Display::Block;
            }
            let none = Style {
                display: Display::None,
                ..Default::default()
            };
            hidden.push(tree.new_leaf(none).expect("leaf"));
        }
        let children = if hidden.is_empty() {
            children
        } else {
            &hidden
        };
        let id = if children.is_empty() {
            let id = tree.new_leaf(style).expect("leaf");
            if context.is_some() {
                tree.set_node_context(id, context).expect("context");
            }
            id
        } else {
            tree.new_with_children(style, children).expect("node")
        };
        if info.len() <= slot(id) {
            info.resize(slot(id) + 1, 0);
        }
        info[slot(id)] = element;
        nodes[element] = Some(id);
        id
    };
    build(case, 0, Direction::Ltr, &mut roots, &mut make)?;
    let root = roots.first().map(|&(_, id)| id);
    let mut top = root;
    if let Some(root) = root.filter(|_| case.page) {
        // The box of the page, which the root sits in as in Chrome
        let style = Style {
            display: Display::Block,
            ..Default::default()
        };
        top = Some(tree.new_with_children(style, &[root]).expect("page"));
    }
    Ok(Built {
        tree,
        info,
        nodes,
        top,
        root,
    })
}

pub fn compute(case: &Case, built: &mut Built) {
    let Some(top) = built.top else { return };
    let available = Size {
        width: space(case.width),
        height: space(case.height),
    };
    built
        .tree
        .compute_layout_with_measure(top, available, |inputs, _, context, style| {
            measure::leaf(inputs, context, style)
        })
        .expect("layout");
}

/// The boxes of a computed tree, by `data-i`.
pub fn read<T: Laid>(
    case: &Case,
    built: &T,
    root: Option<NodeId>,
    from_root: bool,
) -> Vec<[f32; 4]> {
    let count = case.elements.iter().filter_map(|e| e.index).max();
    let mut reader = Reader {
        built,
        case,
        from_root,
        boxes: vec![[0.0; 4]; count.map_or(0, |i| i + 1)],
    };
    if let Some(root) = root {
        let zero = [0.0, 0.0];
        reader.read(root, zero, zero, false, zero, true);
    }
    // One row for each node, in the order of data-i: a box of class m has none
    let mut boxes = reader.boxes;
    let mut answered = vec![false; boxes.len()];
    for e in &case.elements {
        if let Some(i) = e.index {
            answered[i] = true;
        }
    }
    let mut kept = answered.iter();
    boxes.retain(|_| *kept.next().expect("row"));
    boxes
}

/// The boxes of one tree, without rounding by Taffy.
pub fn lay_out(
    case: &Case,
    from_root: bool,
    own_algorithm: bool,
) -> Result<Vec<[f32; 4]>, Unsupported> {
    let mut built = prepare(case, own_algorithm)?;
    built.tree.disable_rounding();
    compute(case, &mut built);
    Ok(read(case, &built, built.root, from_root))
}

pub fn run(input: impl BufRead, from_root: bool, own_algorithm: bool) {
    let stdout = std::io::stdout();
    let mut out = std::io::BufWriter::new(stdout.lock());
    for line in input.lines() {
        let line = line.expect("a line");
        let Some(case) = tree::parse_line(&line) else {
            continue;
        };
        let mut text = case.id.clone();
        match std::panic::catch_unwind(|| lay_out(&case, from_root, own_algorithm)) {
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
