// Copyright (c) nacar contributors.
//
// This source code is licensed under the MIT license found in the
// LICENSE file in the root directory of this source tree.

//! The same trees through Taffy's low-level traits: a tree of our own that
//! drives Taffy's algorithms, as an embedder with its own nodes does. It does
//! for each node what `TaffyTree` does, flex, grid and leaves only.

use taffy::prelude::*;
use taffy::Direction;
use taffy::tree::{ClearState, LayoutInput, LayoutOutput, RunMode};
use taffy::{
    Cache, CacheTree, CalcHandle, compute_cached_layout, compute_flexbox_layout,
    compute_grid_lanes_layout, compute_grid_layout, compute_hidden_layout, compute_oof_layout,
    compute_root_layout, round_layout,
};

use crate::boxes::{self, Laid};
use crate::measure::{self, Context};
use crate::style::Unsupported;
use crate::tree::Case;

struct Node {
    style: Style,
    context: Option<Context>,
    cache: Cache,
    unrounded: Layout,
    final_layout: Layout,
    parent: Option<usize>,
    children: Vec<NodeId>,
    hoisted: Vec<NodeId>,
}

/// The nodes by element. An element without a box keeps an empty slot.
pub struct Low {
    nodes: Vec<Option<Node>>,
    pub root: Option<NodeId>,
    rounding: bool,
}

impl Low {
    pub fn prepare(case: &Case) -> Result<Self, Unsupported> {
        assert!(!case.page, "the low-level tree has no block box");
        let mut nodes: Vec<Option<Node>> = case.elements.iter().map(|_| None).collect();
        let mut roots = Vec::new();
        let mut make = |element: usize,
                        style: Style,
                        extra: &crate::style::Extra,
                        children: &[NodeId]| {
            for &child in children {
                nodes[usize::from(child)].as_mut().expect("a child").parent = Some(element);
            }
            nodes[element] = Some(Node {
                style,
                context: children
                    .is_empty()
                    .then(|| boxes::context_of(case, element, extra))
                    .flatten(),
                cache: Cache::new(),
                unrounded: Layout::with_order(0),
                final_layout: Layout::with_order(0),
                parent: None,
                children: children.to_vec(),
                hoisted: Vec::new(),
            });
            NodeId::from(element)
        };
        boxes::build(case, 0, Direction::Ltr, &mut roots, &mut make)?;
        Ok(Self {
            root: roots.first().map(|&(_, id)| id),
            nodes,
            rounding: true,
        })
    }

    pub fn disable_rounding(&mut self) {
        self.rounding = false;
    }

    pub fn compute(&mut self, available: Size<AvailableSpace>) {
        let Some(root) = self.root else { return };
        compute_root_layout(self, root, available);
        if self.rounding {
            round_layout(self, root);
        }
    }

    fn node(&self, id: NodeId) -> &Node {
        self.nodes[usize::from(id)].as_ref().expect("a node")
    }

    fn node_mut(&mut self, id: NodeId) -> &mut Node {
        self.nodes[usize::from(id)].as_mut().expect("a node")
    }

    pub fn context_mut(&mut self, id: NodeId) -> Option<&mut Context> {
        self.node_mut(id).context.as_mut()
    }

    /// Clears the caches up to the first one that is already empty.
    pub fn mark_dirty(&mut self, id: NodeId) {
        let node = self.node_mut(id);
        if let ClearState::Cleared = node.cache.clear() {
            if let Some(parent) = node.parent {
                self.mark_dirty(NodeId::from(parent));
            }
        }
    }

    pub fn set_style(&mut self, id: NodeId, style: Style) {
        self.node_mut(id).style = style;
        self.mark_dirty(id);
    }
}

impl Laid for Low {
    fn style(&self, id: NodeId) -> &Style {
        &self.node(id).style
    }

    fn unrounded(&self, id: NodeId) -> &Layout {
        &self.node(id).unrounded
    }

    fn kids(&self, id: NodeId) -> Vec<NodeId> {
        self.node(id).children.clone()
    }

    fn element(&self, id: NodeId) -> usize {
        usize::from(id)
    }
}

impl taffy::TraversePartialTree for Low {
    type ChildIter<'a> = std::iter::Copied<std::slice::Iter<'a, NodeId>>;

    fn child_ids(&self, id: NodeId) -> Self::ChildIter<'_> {
        self.node(id).children.iter().copied()
    }

    fn child_count(&self, id: NodeId) -> usize {
        self.node(id).children.len()
    }

    fn get_child_id(&self, id: NodeId, index: usize) -> NodeId {
        self.node(id).children[index]
    }
}

impl taffy::TraverseTree for Low {}

impl taffy::LayoutPartialTree for Low {
    type CustomIdent = String;
    type CoreContainerStyle<'a> = &'a Style;

    fn get_core_container_style(&self, id: NodeId) -> &Style {
        &self.node(id).style
    }

    fn set_unrounded_layout(&mut self, id: NodeId, layout: &Layout) {
        self.node_mut(id).unrounded = *layout;
    }

    fn resolve_calc_value(&self, _: CalcHandle, _: f32) -> f32 {
        0.0
    }

    fn compute_child_layout(&mut self, id: NodeId, inputs: LayoutInput) -> LayoutOutput {
        if inputs.run_mode == RunMode::PerformHiddenLayout {
            self.node_mut(id).final_layout = Layout::with_order(0);
            return compute_hidden_layout(self, id);
        }
        compute_cached_layout(self, id, inputs, |tree, id, inputs| {
            let node = tree.node_mut(id);
            let mut output = match (node.style.display, !node.children.is_empty()) {
                (Display::None, _) => compute_hidden_layout(tree, id),
                (Display::Flex, true) => compute_flexbox_layout(tree, id, inputs),
                (Display::Grid, true) => compute_grid_layout(tree, id, inputs),
                (Display::GridLanes, true) => compute_grid_lanes_layout(tree, id, inputs),
                (_, false) => measure::leaf(inputs, node.context.as_mut(), &node.style),
                (display, true) => panic!("a {display:?} box with children"),
            };
            if inputs.run_mode == RunMode::PerformLayout {
                compute_oof_layout(tree, id, &mut output);
            }
            output
        })
    }
}

impl taffy::LayoutContainingBlock for Low {
    type OofItemStyle<'a> = &'a Style;

    fn get_oof_item_style(&self, id: NodeId) -> &Style {
        &self.node(id).style
    }

    fn clear_hoisted_children(&mut self, id: NodeId) {
        self.node_mut(id).hoisted.clear();
    }

    fn add_hoisted_children(&mut self, id: NodeId, hoisted: &[NodeId]) {
        self.node_mut(id).hoisted.extend_from_slice(hoisted);
    }
}

impl CacheTree for Low {
    fn cache_get(&self, id: NodeId, inputs: &LayoutInput) -> Option<LayoutOutput> {
        self.node(id).cache.get(inputs)
    }

    fn cache_store(&mut self, id: NodeId, inputs: &LayoutInput, output: LayoutOutput) {
        self.node_mut(id).cache.store(inputs, output);
    }

    fn cache_clear(&mut self, id: NodeId) {
        self.node_mut(id).cache.clear();
    }
}

impl taffy::LayoutFlexboxContainer for Low {
    type FlexboxContainerStyle<'a> = &'a Style;
    type FlexboxItemStyle<'a> = &'a Style;

    fn get_flexbox_container_style(&self, id: NodeId) -> &Style {
        &self.node(id).style
    }

    fn get_flexbox_child_style(&self, id: NodeId) -> &Style {
        &self.node(id).style
    }
}

impl taffy::LayoutGridContainer for Low {
    type GridContainerStyle<'a> = &'a Style;
    type GridItemStyle<'a> = &'a Style;

    fn get_grid_container_style(&self, id: NodeId) -> &Style {
        &self.node(id).style
    }

    fn get_grid_child_style(&self, id: NodeId) -> &Style {
        &self.node(id).style
    }
}

impl taffy::RoundTree for Low {
    fn get_unrounded_layout(&self, id: NodeId) -> Layout {
        self.node(id).unrounded
    }

    fn set_final_layout(&mut self, id: NodeId, layout: &Layout) {
        self.node_mut(id).final_layout = *layout;
    }

    fn is_out_of_flow(&self, id: NodeId) -> bool {
        self.node(id).style.position.is_out_of_flow()
    }

    fn hoisted_child_count(&self, id: NodeId) -> usize {
        self.node(id).hoisted.len()
    }

    fn get_hoisted_child_id(&self, id: NodeId, index: usize) -> NodeId {
        self.node(id).hoisted[index]
    }
}
