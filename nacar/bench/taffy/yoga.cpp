/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// The Yoga side of compare.py: the trees that taffy-compare reads (src/tree.rs
// says the format), built with the public C API. A property or a value that
// Yoga cannot express is an error that names it: nothing is skipped in silence.
//
//   yoga-trees boxes <errata, -1 for the default> [--from-root] [file]
//   yoga-trees speed <errata> <operation> <repetitions> <file of one tree>
//
// `boxes` prints the format of the Chrome answers, without rounding. `speed`
// counts one operation (full, no-change, leaf-size, leaf-style or root-resize),
// or with 0 repetitions prints the boxes it leaves.

#include "Speed.h"
#include "Trees.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>

namespace {

int boxes(int argc, char** argv) {
  const long errata = std::strtol(argv[0], nullptr, 0);
  bool fromRoot = false;
  const char* path = nullptr;
  for (int i = 1; i < argc; i++) {
    if (std::strcmp(argv[i], "--from-root") == 0) {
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
    std::string out;
    nacar::Case tree;
    try {
      if (!nacar::parseLine(line, tree)) {
        continue;
      }
      out = tree.id;
      for (const auto& box : nacar::layOut(tree, config, fromRoot)) {
        for (const float value : box) {
          char text[32];
          std::snprintf(text, sizeof(text), " %.4f", value);
          out += text;
        }
      }
    } catch (const nacar::Unsupported& missing) {
      out = tree.id + " !" + missing.name;
    }
    std::puts(out.c_str());
  }
  return 0;
}

} // namespace

int main(int argc, char** argv) {
  if (argc >= 3 && std::strcmp(argv[1], "boxes") == 0) {
    return boxes(argc - 2, argv + 2);
  }
  if (argc == 6 && std::strcmp(argv[1], "speed") == 0) {
    return nacar::speed(
        std::strtol(argv[2], nullptr, 0),
        argv[3],
        std::atoi(argv[4]),
        argv[5]);
  }
  std::fputs(
      "usage: yoga-trees boxes <errata> [--from-root] [file]\n"
      "       yoga-trees speed <errata> <operation> <repetitions> <file>\n",
      stderr);
  return 2;
}
