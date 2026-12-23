/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

// What GCC inlines depends on its whole translation unit, so code added
// anywhere in one could take a hot call out of line. The hot functions state
// the choice instead. MSVC has neither attribute.

// Keeps a function out of line with GCC alone, for one that GCC keeps out of
// line until the unit changes and that Clang gains from inlining
#if defined(__GNUC__) && !defined(__clang__)
#define YOGA_NOINLINE_GCC [[gnu::noinline]]
#else
#define YOGA_NOINLINE_GCC
#endif

// Inlines every call in the function's body, and the calls inside those, except
// calls of noinline functions
#if __has_cpp_attribute(gnu::flatten)
#define YOGA_FLATTEN [[gnu::flatten]]
#else
#define YOGA_FLATTEN
#endif

// Keeps a function out of line, which is also where a flattened caller stops
#if __has_cpp_attribute(gnu::noinline)
#define YOGA_NOINLINE [[gnu::noinline]]
#else
#define YOGA_NOINLINE
#endif

// Copies a function into every caller
#if __has_cpp_attribute(gnu::always_inline)
#define YOGA_ALWAYS_INLINE [[gnu::always_inline]]
#else
#define YOGA_ALWAYS_INLINE
#endif
