// Copyright (c) nacar contributors.
//
// This source code is licensed under the MIT license found in the
// LICENSE file in the root directory of this source tree.

//! The Taffy side of compare.py.
//!
//!   taffy-compare boxes [--from-root] [--own-algorithm] [file]
//!   taffy-compare speed <tree|low> <operation> <repetitions> <file of one tree>

mod boxes;
mod counters;
mod low;
mod measure;
mod speed;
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
            let own_algorithm = rest.iter().any(|a| a == "--own-algorithm");
            match rest.iter().find(|a| !a.starts_with("--")) {
                Some(path) => {
                    let file = std::fs::File::open(path).expect("the file of trees");
                    boxes::run(BufReader::new(file), from_root, own_algorithm);
                }
                None => boxes::run(std::io::stdin().lock(), from_root, own_algorithm),
            }
        }
        "speed" if rest.len() == 4 => {
            let repetitions = rest[2].parse().expect("repetitions");
            match rest[0].as_str() {
                "tree" => speed::run::<boxes::Built>(&rest[1], repetitions, &rest[3]),
                "low" => speed::run::<low::Low>(&rest[1], repetitions, &rest[3]),
                other => panic!("no such tree: {other}"),
            }
        }
        _ => {
            eprintln!("usage: taffy-compare boxes [--from-root] [--own-algorithm] [file]");
            eprintln!("       taffy-compare speed <tree|low> <operation> <repetitions> <file>");
            std::process::exit(2);
        }
    }
}
