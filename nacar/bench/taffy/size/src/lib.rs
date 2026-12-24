//! The smallest C interface that does with Taffy what a program does with
//! Yoga's: build a tree, change it, lay it out and read the boxes. What the
//! linker keeps of it is Taffy's size. Without a feature the library is empty,
//! which is the size of a Rust library before any Taffy.
//!
//! A style crosses as a pointer, so that the compiler cannot assume any of its
//! values and drop the code that reads them.

#[unsafe(no_mangle)]
pub extern "C" fn ts_nothing() {}

#[cfg(feature = "matched")]
mod interface {
    use taffy::prelude::*;

    type Tree = TaffyTree<usize>;
    type Measure = extern "C" fn(context: usize, width: f32, height: f32, out: &mut [f32; 2]);

    #[unsafe(no_mangle)]
    pub extern "C" fn ts_new() -> *mut Tree {
        Box::into_raw(Box::new(Tree::new()))
    }

    /// # Safety
    /// `tree` comes from `ts_new` and is not used again.
    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn ts_free(tree: *mut Tree) {
        drop(unsafe { Box::from_raw(tree) });
    }

    /// # Safety
    /// `tree` comes from `ts_new` and `style` points to a `Style`.
    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn ts_leaf(tree: &mut Tree, style: *const Style, context: usize) -> u64 {
        tree.new_leaf_with_context(unsafe { (*style).clone() }, context)
            .map_or(0, u64::from)
    }

    /// # Safety
    /// `style` points to a `Style` and `children` to `count` nodes of `tree`.
    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn ts_node(
        tree: &mut Tree,
        style: *const Style,
        children: *const NodeId,
        count: usize,
    ) -> u64 {
        let children = unsafe { std::slice::from_raw_parts(children, count) };
        tree.new_with_children(unsafe { (*style).clone() }, children)
            .map_or(0, u64::from)
    }

    /// # Safety
    /// `style` points to a `Style`.
    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn ts_set_style(tree: &mut Tree, node: u64, style: *const Style) -> bool {
        tree.set_style(node.into(), unsafe { (*style).clone() }).is_ok()
    }

    #[unsafe(no_mangle)]
    pub extern "C" fn ts_insert(tree: &mut Tree, parent: u64, index: usize, child: u64) -> bool {
        tree.insert_child_at_index(parent.into(), index, child.into()).is_ok()
    }

    #[unsafe(no_mangle)]
    pub extern "C" fn ts_remove(tree: &mut Tree, parent: u64, child: u64) -> bool {
        tree.remove_child(parent.into(), child.into()).is_ok()
    }

    #[unsafe(no_mangle)]
    pub extern "C" fn ts_dirty(tree: &mut Tree, node: u64) -> bool {
        tree.mark_dirty(node.into()).is_ok()
    }

    #[unsafe(no_mangle)]
    pub extern "C" fn ts_layout(
        tree: &mut Tree,
        root: u64,
        width: f32,
        height: f32,
        measure: Measure,
    ) -> bool {
        let space = |v: f32| {
            if v.is_nan() {
                AvailableSpace::MaxContent
            } else {
                AvailableSpace::Definite(v)
            }
        };
        tree.compute_layout_with_measure(
            root.into(),
            Size { width: space(width), height: space(height) },
            |inputs, _, context, style| {
                let context = context.copied();
                taffy::compute_leaf_layout(
                    inputs,
                    style,
                    |_, _| 0.0,
                    |known, _| {
                        let mut size = [0.0; 2];
                        if let Some(context) = context {
                            measure(
                                context,
                                known.width.unwrap_or(f32::NAN),
                                known.height.unwrap_or(f32::NAN),
                                &mut size,
                            );
                        }
                        Size { width: size[0], height: size[1] }
                    },
                )
            },
        )
        .is_ok()
    }

    #[unsafe(no_mangle)]
    pub extern "C" fn ts_box(tree: &Tree, node: u64, out: &mut [f32; 4]) -> bool {
        tree.layout(node.into())
            .map(|l| *out = [l.location.x, l.location.y, l.size.width, l.size.height])
            .is_ok()
    }
}
