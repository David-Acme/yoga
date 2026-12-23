/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// The Yoga side of compare.py: the trees that taffy-compare reads (src/tree.rs
// says the format), built with the public C API and printed in the format of
// the Chrome answers. A property or a value that Yoga cannot express is an
// error that names it: nothing is skipped in silence.
//
//   yoga-boxes <errata, -1 for the default> [--from-root] [file]

#include "Trees.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fputs("usage: yoga-boxes <errata> [--from-root] [file]\n", stderr);
    return 2;
  }
  const long errata = std::strtol(argv[1], nullptr, 0);
  bool fromRoot = false;
  const char* path = nullptr;
  for (int i = 2; i < argc; i++) {
    if (std::string(argv[i]) == "--from-root") {
      fromRoot = true;
    } else {
      path = argv[i];
    }
  }
  std::ifstream file;
  if (path != nullptr) {
    file.open(path);
    if (!file) {
      std::fprintf(stderr, "cannot open %s\n", path);
      return 1;
    }
  }
  std::istream& input = path != nullptr ? file : std::cin;
  const nacar::Config config(errata);
  std::string line;
  while (std::getline(input, line)) {
    nacar::Case tree;
    if (!nacar::parseLine(line, tree)) {
      continue;
    }
    std::string out = tree.id;
    try {
      for (const auto& box : nacar::layOut(tree, config, fromRoot)) {
        for (const float value : box) {
          char text[32];
          std::snprintf(text, sizeof(text), " %.4f", value);
          out += text;
        }
      }
    } catch (const nacar::Unsupported& missing) {
      out += " !" + missing.name;
    }
    std::puts(out.c_str());
  }
  return 0;
}
