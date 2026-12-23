// Copyright (c) nacar contributors.
//
// This source code is licensed under the MIT license found in the
// LICENSE file in the root directory of this source tree.

//! The Taffy side of compare.py.
//!
//!   taffy-compare boxes [--from-root] [file]

mod boxes;
mod measure;
mod style;
mod tree;

use std::io::BufReader;

fn main() {
    let mut args = std::env::args().skip(1);
    let command = args.next().unwrap_or_default();
    let rest: Vec<String> = args.collect();
    match command.as_str() {
        "boxes" => {
            let from_root = rest.iter().any(|a| a == "--from-root");
            match rest.iter().find(|a| !a.starts_with("--")) {
                Some(path) => {
                    let file = std::fs::File::open(path).expect("the file of trees");
                    boxes::run(BufReader::new(file), from_root);
                }
                None => boxes::run(std::io::stdin().lock(), from_root),
            }
        }
        _ => {
            eprintln!("usage: taffy-compare boxes [--from-root] [file]");
            std::process::exit(2);
        }
    }
}
