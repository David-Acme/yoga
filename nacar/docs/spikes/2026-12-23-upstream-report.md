# The fork against upstream, measured by one command (2026-12-23)

> **Dated study.** Upstream is `b38f9324` (2026-12-10), the commit this fork
> started from. Head is `b7bf1618` on `integrate`. It takes over from the figures
> of [against upstream](2026-12-22-against-upstream.md), which came from separate
> runs by hand. Cycles were measured on a loaded machine: read their spread.

## Question

How much better is the fork than the Yoga it started from, in one figure and in
detail, from a command that anyone can run?

## How it was measured

[`against_upstream.py`](../../bench/against_upstream.py), as the
[benchmark reference](../reference/benchmark.md#against-upstream) describes. Run it
with:

```sh
python3 nacar/bench/against_upstream.py --out build/upstream --head b7bf1618 \
  --linker <path to ld.lld>
```

[The report](#the-report), at the end, is what the command wrote.

## What to know about the figures

- **Time** was measured while other builds kept the load at 49 to 59, so 30 of the
  35 screen rows are wider than 2 % on their own. Both engines took turns, so the
  load adds spread and does not favour one. The overall interval is narrow because
  the noise of single rows averages out.
- **Upstream has grid lanes**, behind `YGExperimentalFeatureGridLanes`. No screen
  row and no scenario was one that it cannot run.
- **Different output** takes 3 of the 103 scenarios out of the mean of
  instructions. None of the screen rows.
- **The percent trees that only upstream matches** show one gap. The one that was cut
  down (seed 448) is a column of automatic height holding an item with a flex basis
  of 10 px around 41 px of content. The fork gives the item 10, upstream 41 and
  Chrome 41, its [automatic minimum size](https://www.w3.org/TR/css-flexbox-1/#min-size-auto).
  10 is Chrome's answer with `min-height: 0`, which is what the default erratum
  `MinSizeUndefinedInsteadOfAuto` asks for. With that erratum off, the fork should
  give 41. It does not, because neither engine applies the automatic minimum to an
  item that does not flex: in a column 100 px high, both give 10 and Chrome 41.
  Upstream lands on 41 in the column of automatic height because it measures the
  content there under every erratum. `flex: 1` in such a column gives 41 in both
  engines. The other 37 percent trees and the 2 flex trees were not examined.

## What differs from the earlier study

The tool reproduces the earlier figures when it is given the earlier head,
`--head 81b11008`:

| Figure                                     |   Earlier study | The tool at `81b11008` |
| :----------------------------------------- | --------------: | ---------------------: |
| Fewer instructions, all scenarios          |            29 % |                 29.5 % |
| The same without `percent-200-owner-noise` |            31 % |                 31.7 % |
| Flex histories unlike a new tree, the fork |   1,091 / 1,115 |          1,091 / 1,115 |
| Grid histories unlike a new tree, the fork |     996 / 1,024 |            996 / 1,024 |
| The same, upstream, flex                   | 12,940 / 14,791 |        12,940 / 14,791 |
| The same, upstream, grid                   |   9,322 / 9,819 |          9,322 / 9,819 |

So the differences below come from the later commits and from what is counted:

- **Instructions:** 29 % fewer became 34.4 % fewer. The head is 165 commits later,
  and the new mean leaves out the 3 scenarios that give another layout. With all
  103, as the earlier study counted, it is 32.1 %, and 34.1 % without
  `percent-200-owner-noise`. The `percent` row goes to 16,079 instructions, not
  16,619.
- **Histories:** the fork's four figures fell to 1,070, 1,113, 989 and 1,023.
- **Chrome flex trees and type sizes:** the same.
- **Library size, percent trees, allocations and results that are not finite:**
  not in the earlier study.

The speed figures of the earlier study were of trees of 2,000 nodes, and its
cycles of the head `a2b13787`. The same eight rows at `b7bf1618`, with 14
function orders and 3 rounds, on a machine with a load of 73 to 116:

| Scenario                | Cycles, earlier | Cycles, this head (95 %) | Instructions, earlier | Instructions, this head |
| :---------------------- | --------------: | -----------------------: | --------------------: | ----------------------: |
| list, 2000, first       |            -16% |      -19% (-23% to -16%) |                  -19% |                    -21% |
| flat, 2000, first       |            -21% |      -26% (-27% to -24%) |                  -21% |                    -24% |
| nested, 2000, first     |            -15% |      -18% (-21% to -16%) |                  -19% |                    -22% |
| text, 2000, first       |            -22% |      -20% (-22% to -18%) |                  -21% |                    -22% |
| flat, 2000, one leaf    |            -33% |      -35% (-37% to -34%) |                  -34% |                    -35% |
| nested, 2000, one leaf  |            -39% |      -41% (-44% to -38%) |                  -45% |                    -46% |
| text, 2000, one leaf    |            -32% |      -33% (-35% to -30%) |                  -32% |                    -33% |
| text, 2000, root's size |            -27% |      -26% (-28% to -24%) |                  -27% |                    -28% |

The ratios agree. The cycles themselves do not: a node of upstream's list took
1,311 cycles with the other builds frozen and takes 2,720 here, at the same
instructions. So **the milliseconds below are about twice those of a quiet
machine**, for both engines. Run `--sections cycles` on a quiet machine before
quoting a time.

## The report

- Upstream `b38f9324`, fork `b7bf1618`, written 2026-12-23.
- g++ (GCC) 16.2.1 20260810; flags `-std=c++20 -O2 -DNDEBUG -fPIC -fvisibility=hidden -fno-omit-frame-pointer -fexceptions -frtti -ffunction-sections -fdata-sections -fno-fast-math -ffp-contract=off` for both.
- AMD Ryzen 7 5825U with Radeon Graphics, Linux 6.18.63-2-lts.

### In short

- **Time:** 1.47x faster (95 % 1.45 to 1.50), which is 32.2 % less time: the geometric mean of the cycles of 35 of 35 screen rows. Rows too noisy on their own: 30.
- **Instructions:** 1.55x fewer (35.6 % less) over 35 of 35 screen rows.
- **All scenarios:** 1.52x fewer instructions (34.4 % less), the geometric mean of 100 of 103.
- **Chrome, flex trees:** 90.8 % match, against 72.9 % upstream.
- **Chrome, percent trees:** 72.1 % match, against 59.9 % upstream.
- **Flex histories:** 2.7 % end unlike a new tree, against 32.4 % upstream.
- **Grid histories:** 2.5 % end unlike a new tree, against 23.3 % upstream.

### What got worse

- instructions, percent-200-owner-noise: 1,041 → 16,079
- memory, sizeof style: 160 → 176 bytes
- memory, sizeof layout_results: 396 → 412 bytes
- memory, sizeof config: 48 → 64 bytes
- library size, g++ (GCC) 16.2.1 20260810: 326,691 → 521,832 bytes of code
- library size, clang version 23.1.5: 305,664 → 421,753 bytes of code
- Chrome, flex trees, errata none: matched upstream and not in the fork: 2 (seeds 495, 2725)
- Chrome, flex trees, errata default: matched upstream and not in the fork: 1 (seeds 495)
- Chrome, percent trees, errata none: matched upstream and not in the fork: 38 (seeds 165, 441, 448, 504, 561, 635, 741, 764, 823, 1224, 1407, 1912, and 26 more)
- Chrome, percent trees, errata default: matched upstream and not in the fork: 30 (seeds 165, 441, 448, 504, 561, 635, 741, 764, 823, 1928, 2332, 2464, and 18 more)
- flex histories, errata none: 6 that differ from a new tree in the fork and not upstream (seeds 9219, 21235, 25030, 29210, 33316, 36745)
- flex histories, errata default: 7 that differ from a new tree in the fork and not upstream (seeds 201, 9031, 21235, 22457, 25030, 29210, 38650)
- grid histories, errata none: 4 that differ from a new tree in the fork and not upstream (seeds 14518, 20490, 30993, 34575)
- grid histories, errata default: 6 that differ from a new tree in the fork and not upstream (seeds 1649, 5191, 20490, 21266, 30993, 34575)

### Speed of a screen of 600 nodes

Cycles are of one CPU, user mode, 12 function orders and 3 rounds, interleaved; load 49 to 59. Milliseconds are cycles at 2 GHz. A busy machine takes more cycles for the same work, so read them against each other. A row whose 95 % interval is wider than 2 % is too noisy to trust on its own. It stays in the mean, because leaving noisy rows out keeps mostly the long ones.

| Tree        | Operation   | Instr. upstream | Instr. fork | Fewer | Cycles upstream | Cycles fork |  Times faster (95 %) | ms upstream | ms fork |                               In the mean |
| :---------- | :---------- | --------------: | ----------: | ----: | --------------: | ----------: | -------------------: | ----------: | ------: | ----------------------------------------: |
| list        | full        |       2,397,826 |   1,893,046 | 1.27x |       1,550,195 |   1,280,211 | 1.21x (1.16 to 1.26) |       0.775 |   0.640 |  yes, too noisy, about 217 orders for 1 % |
| list        | leaf-size   |         417,953 |     163,101 | 2.56x |         221,657 |      96,518 | 2.30x (2.23 to 2.36) |       0.111 |   0.048 |  yes, too noisy, about 100 orders for 1 % |
| list        | leaf-style  |         418,048 |     163,031 | 2.56x |         220,970 |      96,858 | 2.28x (2.20 to 2.36) |       0.110 |   0.048 |  yes, too noisy, about 155 orders for 1 % |
| list        | root-resize |       2,031,250 |   1,494,165 | 1.36x |       1,319,656 |   1,013,732 | 1.30x (1.24 to 1.36) |       0.660 |   0.507 |  yes, too noisy, about 260 orders for 1 % |
| list        | clone-leaf  |         263,266 |     219,193 | 1.20x |         180,391 |     153,252 | 1.18x (1.13 to 1.23) |       0.090 |   0.077 |  yes, too noisy, about 218 orders for 1 % |
| flat        | full        |       2,065,547 |   1,578,569 | 1.31x |       1,199,412 |     879,146 | 1.36x (1.34 to 1.39) |       0.600 |   0.440 |                                       yes |
| flat        | leaf-size   |       1,581,302 |   1,033,681 | 1.53x |         835,864 |     534,305 | 1.56x (1.52 to 1.61) |       0.418 |   0.267 |  yes, too noisy, about 110 orders for 1 % |
| flat        | leaf-style  |       1,581,397 |   1,033,562 | 1.53x |         818,232 |     527,738 | 1.55x (1.50 to 1.60) |       0.409 |   0.264 |  yes, too noisy, about 134 orders for 1 % |
| flat        | root-resize |       2,078,595 |   1,591,144 | 1.31x |       1,184,401 |     878,534 | 1.35x (1.32 to 1.38) |       0.592 |   0.439 |   yes, too noisy, about 67 orders for 1 % |
| flat        | clone-leaf  |       1,833,887 |   1,324,899 | 1.38x |       1,119,148 |     829,719 | 1.35x (1.29 to 1.41) |       0.560 |   0.415 |  yes, too noisy, about 217 orders for 1 % |
| nested      | full        |       4,060,749 |   3,169,940 | 1.28x |       2,773,974 |   2,221,828 | 1.25x (1.21 to 1.29) |       1.387 |   1.111 |  yes, too noisy, about 125 orders for 1 % |
| nested      | leaf-size   |         594,901 |     290,635 | 2.05x |         372,592 |     207,383 | 1.80x (1.70 to 1.90) |       0.186 |   0.104 |  yes, too noisy, about 380 orders for 1 % |
| nested      | leaf-style  |         462,660 |     187,523 | 2.47x |         280,086 |     137,453 | 2.04x (1.97 to 2.11) |       0.140 |   0.069 |  yes, too noisy, about 151 orders for 1 % |
| nested      | root-resize |       3,077,811 |   2,256,305 | 1.36x |       2,093,937 |   1,627,076 | 1.29x (1.24 to 1.34) |       1.047 |   0.814 |  yes, too noisy, about 205 orders for 1 % |
| nested      | clone-leaf  |         424,158 |     334,880 | 1.27x |         311,244 |     264,128 | 1.18x (1.12 to 1.24) |       0.156 |   0.132 |  yes, too noisy, about 330 orders for 1 % |
| text        | full        |       8,650,169 |   6,771,068 | 1.28x |       5,499,748 |   4,340,647 | 1.27x (1.22 to 1.32) |       2.750 |   2.170 |  yes, too noisy, about 191 orders for 1 % |
| text        | leaf-size   |         340,466 |     149,529 | 2.28x |         218,332 |     110,495 | 1.98x (1.90 to 2.05) |       0.109 |   0.055 |  yes, too noisy, about 161 orders for 1 % |
| text        | leaf-style  |         330,699 |     143,878 | 2.30x |         214,618 |     107,761 | 1.99x (1.90 to 2.09) |       0.107 |   0.054 |  yes, too noisy, about 250 orders for 1 % |
| text        | root-resize |       5,404,465 |   3,779,580 | 1.43x |       3,455,155 |   2,507,151 | 1.38x (1.32 to 1.44) |       1.728 |   1.254 |  yes, too noisy, about 223 orders for 1 % |
| text        | clone-leaf  |         210,926 |     167,286 | 1.26x |         163,189 |     137,152 | 1.19x (1.15 to 1.23) |       0.082 |   0.069 |  yes, too noisy, about 110 orders for 1 % |
| grid-flat   | full        |       7,111,965 |   6,379,248 | 1.11x |       4,153,294 |   3,768,334 | 1.10x (1.09 to 1.12) |       2.077 |   1.884 |                                       yes |
| grid-flat   | leaf-size   |       6,368,638 |   5,560,301 | 1.15x |       3,642,516 |   3,207,842 | 1.14x (1.12 to 1.15) |       1.821 |   1.604 |                                       yes |
| grid-flat   | leaf-style  |       6,368,733 |   5,560,182 | 1.15x |       3,592,028 |   3,216,228 | 1.12x (1.10 to 1.14) |       1.796 |   1.608 |                                       yes |
| grid-flat   | root-resize |       6,887,068 |   6,144,866 | 1.12x |       4,010,201 |   3,608,650 | 1.11x (1.08 to 1.14) |       2.005 |   1.804 |   yes, too noisy, about 84 orders for 1 % |
| grid-flat   | clone-leaf  |       6,627,554 |   5,851,288 | 1.13x |       3,915,412 |   3,495,478 | 1.12x (1.10 to 1.14) |       1.958 |   1.748 |                                       yes |
| grid-nested | full        |      15,216,525 |  13,786,948 | 1.10x |       8,709,472 |   8,069,784 | 1.08x (1.06 to 1.10) |       4.355 |   4.035 |   yes, too noisy, about 60 orders for 1 % |
| grid-nested | leaf-size   |         938,502 |     646,674 | 1.45x |         553,938 |     387,886 | 1.43x (1.39 to 1.47) |       0.277 |   0.194 |   yes, too noisy, about 93 orders for 1 % |
| grid-nested | leaf-style  |         685,046 |     412,457 | 1.66x |         401,655 |     248,934 | 1.61x (1.54 to 1.69) |       0.201 |   0.124 |  yes, too noisy, about 230 orders for 1 % |
| grid-nested | root-resize |         293,199 |      50,227 | 5.84x |         169,659 |      38,832 | 4.37x (4.22 to 4.52) |       0.085 |   0.019 |  yes, too noisy, about 139 orders for 1 % |
| grid-nested | clone-leaf  |         750,482 |     682,939 | 1.10x |         484,600 |     455,350 | 1.06x (1.03 to 1.11) |       0.242 |   0.228 |  yes, too noisy, about 170 orders for 1 % |
| grid-text   | full        |      33,297,794 |  25,569,766 | 1.30x |      19,153,001 |  15,537,122 | 1.23x (1.19 to 1.28) |       9.577 |   7.769 |  yes, too noisy, about 147 orders for 1 % |
| grid-text   | leaf-size   |       1,650,215 |   1,125,253 | 1.47x |         995,246 |     699,821 | 1.42x (1.38 to 1.46) |       0.498 |   0.350 |  yes, too noisy, about 104 orders for 1 % |
| grid-text   | leaf-style  |         878,901 |     586,627 | 1.50x |         542,714 |     365,513 | 1.48x (1.44 to 1.53) |       0.271 |   0.183 |  yes, too noisy, about 128 orders for 1 % |
| grid-text   | root-resize |         205,524 |      50,227 | 4.09x |         150,505 |      40,373 | 3.73x (3.36 to 4.10) |       0.075 |   0.020 | yes, too noisy, about 1196 orders for 1 % |
| grid-text   | clone-leaf  |       1,565,259 |   1,176,654 | 1.33x |         973,238 |     789,716 | 1.23x (1.20 to 1.26) |       0.487 |   0.395 |   yes, too noisy, about 75 orders for 1 % |

### Instructions of every benchmark scenario

| Scenario                     |    Upstream |        Fork |  Fewer |      In the mean |
| :--------------------------- | ----------: | ----------: | -----: | ---------------: |
| flat-200-full                |     688,454 |     526,144 |  1.31x |              yes |
| flat-200-leaf-size           |     527,809 |     346,056 |  1.53x |              yes |
| flat-200-leaf-style          |     527,904 |     345,937 |  1.53x |              yes |
| flat-200-no-change           |         957 |         716 |  1.34x |              yes |
| flat-200-root-resize         |     692,302 |     530,319 |  1.31x |              yes |
| flat-200-clone-leaf          |     612,865 |     444,051 |  1.38x |              yes |
| flat-2000-full               |   6,885,431 |   5,262,146 |  1.31x |              yes |
| flat-2000-leaf-size          |   5,268,586 |   3,440,458 |  1.53x |              yes |
| flat-2000-leaf-style         |   5,268,681 |   3,440,339 |  1.53x |              yes |
| flat-2000-no-change          |         957 |         716 |  1.34x |              yes |
| flat-2000-root-resize        |   6,930,679 |   5,304,121 |  1.31x |              yes |
| flat-2000-clone-leaf         |   6,146,498 |   4,422,256 |  1.39x |              yes |
| flat-10000-full              |  34,428,000 |  26,311,052 |  1.31x |              yes |
| flat-10000-leaf-size         |  26,338,871 |  17,193,364 |  1.53x |              yes |
| flat-10000-leaf-style        |  26,338,966 |  17,193,245 |  1.53x |              yes |
| flat-10000-no-change         |         957 |         716 |  1.34x |              yes |
| flat-10000-root-resize       |  34,656,964 |  26,521,027 |  1.31x |              yes |
| flat-10000-clone-leaf        |  30,615,172 |  22,092,599 |  1.39x |              yes |
| nested-200-full              |   1,201,380 |     939,699 |  1.28x |              yes |
| nested-200-leaf-size         |     435,366 |     292,261 |  1.49x |              yes |
| nested-200-leaf-style        |     317,367 |     199,373 |  1.59x |              yes |
| nested-200-no-change         |       1,012 |         716 |  1.41x |              yes |
| nested-200-root-resize       |     930,197 |     685,035 |  1.36x |              yes |
| nested-200-clone-leaf        |     426,532 |     336,120 |  1.27x |              yes |
| nested-2000-full             |  17,912,293 |  14,047,783 |  1.28x |              yes |
| nested-2000-leaf-size        |   2,603,880 |   1,394,712 |  1.87x |              yes |
| nested-2000-leaf-style       |   1,002,711 |     167,024 |  6.00x |              yes |
| nested-2000-no-change        |       1,012 |         716 |  1.41x |              yes |
| nested-2000-root-resize      |   9,739,428 |   6,905,599 |  1.41x |              yes |
| nested-2000-clone-leaf       |   2,299,083 |   1,693,930 |  1.36x |              yes |
| nested-10000-full            | 123,598,966 |  95,738,733 |  1.29x |              yes |
| nested-10000-leaf-size       |  20,467,382 |  12,579,238 |  1.63x |              yes |
| nested-10000-leaf-style      |   5,089,730 |     836,217 |  6.09x |              yes |
| nested-10000-no-change       |       1,012 |         716 |  1.41x |              yes |
| nested-10000-root-resize     |  54,512,023 |  38,431,118 |  1.42x |              yes |
| nested-10000-clone-leaf      |  20,398,878 |  14,916,282 |  1.37x |              yes |
| text-200-full                |   2,654,039 |   2,097,707 |  1.27x |              yes |
| text-200-leaf-size           |     514,646 |     357,201 |  1.44x |              yes |
| text-200-leaf-style          |     227,949 |     143,878 |  1.58x |              yes |
| text-200-no-change           |       1,012 |         716 |  1.41x |              yes |
| text-200-root-resize         |   1,807,872 |   1,287,927 |  1.40x |              yes |
| text-200-clone-leaf          |     524,349 |     401,060 |  1.31x |              yes |
| text-2000-full               |  45,524,817 |  35,704,625 |  1.28x |              yes |
| text-2000-leaf-size          |   4,614,349 |   3,110,441 |  1.48x |              yes |
| text-2000-leaf-style         |     851,338 |     272,583 |  3.12x |              yes |
| text-2000-no-change          |       1,012 |         716 |  1.41x |              yes |
| text-2000-root-resize        |  44,689,767 |  32,096,582 |  1.39x |              yes |
| text-2000-clone-leaf         |   4,516,298 |   3,409,659 |  1.32x |              yes |
| text-10000-full              | 240,888,474 | 187,659,354 |  1.28x |              yes |
| text-10000-leaf-size         |  27,796,349 |  19,208,611 |  1.45x |              yes |
| text-10000-leaf-style        |   4,093,785 |   1,171,492 |  3.49x |              yes |
| text-10000-no-change         |       1,012 |         716 |  1.41x |              yes |
| text-10000-root-resize       | 223,568,647 | 160,814,784 |  1.39x |              yes |
| text-10000-clone-leaf        |  28,505,063 |  21,545,655 |  1.32x |              yes |
| list-200-full                |     799,184 |     630,904 |  1.27x |              yes |
| list-200-grow-whole          |     155,852 |      68,750 |  2.27x |              yes |
| list-200-grow-fraction       |     160,204 |      92,304 |  1.74x |              yes |
| list-200-clone-leaf          |     109,992 |      91,181 |  1.21x |              yes |
| list-2000-full               |   7,993,129 |   6,310,624 |  1.27x |              yes |
| list-2000-grow-whole         |   1,335,452 |     493,500 |  2.71x |              yes |
| list-2000-grow-fraction      |   1,380,145 |     740,794 |  1.86x |              yes |
| list-2000-clone-leaf         |     801,562 |     667,540 |  1.20x |              yes |
| list-10000-full              |  39,966,098 |  31,553,621 |  1.27x |              yes |
| list-10000-grow-whole        |   6,577,474 |   2,380,497 |  2.76x |              yes |
| list-10000-grow-fraction     |   6,800,667 |   3,617,791 |  1.88x |              yes |
| list-10000-clone-leaf        |   3,899,493 |   3,237,654 |  1.20x |              yes |
| grid-flat-200-full           |   1,813,600 |   1,569,644 |  1.16x |              yes |
| grid-flat-200-leaf-size      |   1,564,846 |   1,296,409 |  1.21x |              yes |
| grid-flat-200-leaf-style     |   1,564,941 |   1,296,290 |  1.21x |              yes |
| grid-flat-200-no-change      |         957 |         716 |  1.34x |              yes |
| grid-flat-200-root-resize    |   1,736,076 |   1,489,374 |  1.17x |              yes |
| grid-flat-200-clone-leaf     |   1,651,937 |   1,394,636 |  1.18x |              yes |
| grid-flat-2000-full          |  43,296,820 |  40,853,172 |  1.06x |              yes |
| grid-flat-2000-leaf-size     |  40,822,620 |  38,124,633 |  1.07x |              yes |
| grid-flat-2000-leaf-style    |  40,822,715 |  38,124,514 |  1.07x |              yes |
| grid-flat-2000-no-change     |         957 |         716 |  1.34x |              yes |
| grid-flat-2000-root-resize   |  42,556,250 |  40,079,798 |  1.06x |              yes |
| grid-flat-2000-clone-leaf    |  41,700,049 |  39,106,116 |  1.07x |              yes |
| grid-nested-200-full         |   4,863,967 |   4,403,553 |  1.10x |              yes |
| grid-nested-200-leaf-size    |     778,885 |     647,241 |  1.20x |              yes |
| grid-nested-200-leaf-style   |     526,165 |     413,116 |  1.27x |              yes |
| grid-nested-200-no-change    |       1,012 |         716 |  1.41x |              yes |
| grid-nested-200-root-resize  |   2,079,509 |   1,863,775 |  1.12x |              yes |
| grid-nested-200-clone-leaf   |     750,848 |     683,669 |  1.10x |              yes |
| grid-nested-2000-full        |  45,291,297 |  40,993,465 |  1.10x |              yes |
| grid-nested-2000-leaf-size   |   3,684,830 |   2,667,057 |  1.38x | different output |
| grid-nested-2000-leaf-style  |   1,396,967 |     550,539 |  2.54x |              yes |
| grid-nested-2000-no-change   |       1,012 |         716 |  1.41x |              yes |
| grid-nested-2000-root-resize |     857,399 |      50,227 | 17.07x |              yes |
| grid-nested-2000-clone-leaf  |   3,119,467 |   2,820,188 |  1.11x | different output |
| grid-text-200-full           |   9,027,344 |   7,021,516 |  1.29x |              yes |
| grid-text-200-leaf-size      |   5,054,243 |   3,760,533 |  1.34x |              yes |
| grid-text-200-leaf-style     |     672,751 |     515,026 |  1.31x |              yes |
| grid-text-200-no-change      |       1,012 |         716 |  1.41x |              yes |
| grid-text-200-root-resize    |     102,774 |      50,227 |  2.05x |              yes |
| grid-text-200-clone-leaf     |   5,154,957 |   3,874,222 |  1.33x |              yes |
| grid-text-2000-full          |  95,715,288 |  74,358,224 |  1.29x |              yes |
| grid-text-2000-leaf-size     |  48,591,534 |  36,002,158 |  1.35x |              yes |
| grid-text-2000-leaf-style    |   1,322,102 |     689,292 |  1.92x |              yes |
| grid-text-2000-no-change     |       1,012 |         716 |  1.41x |              yes |
| grid-text-2000-root-resize   |     565,149 |      50,227 | 11.25x |              yes |
| grid-text-2000-clone-leaf    |  49,596,015 |  37,126,825 |  1.34x |              yes |
| percent-200-owner-noise      |       1,041 |      16,079 |  0.06x | different output |

A scenario or screen row where the fork allocates more, holds more bytes or asks for more measurements is under What got worse.

### Memory

| Type, bytes             | Upstream | Fork |
| :---------------------- | -------: | ---: |
| sizeof `node`           |      688 |  680 |
| sizeof `style`          |      160 |  176 |
| sizeof `layout_results` |      396 |  412 |
| sizeof `config`         |       48 |   64 |

Heap in use after the first layout, per node, with the allocator's headers.

| Tree              | Bytes upstream | Bytes fork | Allocations upstream | Allocations fork |
| :---------------- | -------------: | ---------: | -------------------: | ---------------: |
| list-600          |            720 |        704 |                 1.76 |             1.51 |
| list-10000        |            714 |        698 |                 1.75 |             1.50 |
| flat-600          |            699 |        683 |                 1.02 |             1.02 |
| flat-10000        |            716 |        700 |                 1.00 |             1.00 |
| nested-600        |            694 |        678 |                 2.05 |             1.50 |
| nested-10000      |            713 |        697 |                 2.67 |             1.50 |
| text-600          |            694 |        678 |                 2.21 |             1.50 |
| text-10000        |            713 |        697 |                 3.24 |             1.50 |
| grid-flat-600     |            702 |        686 |                 1.05 |             1.05 |
| grid-flat-10000   |            716 |        700 |                 1.00 |             1.00 |
| grid-nested-600   |            740 |        725 |                10.24 |            10.24 |
| grid-nested-10000 |            753 |        737 |                 9.71 |             9.71 |
| grid-text-600     |            725 |        709 |                10.24 |            10.24 |
| grid-text-10000   |            753 |        737 |                 9.71 |             9.71 |

### Library size

Bytes of code of the static library (`size -t`), same flags.

| Compiler                  | Upstream |    Fork |  Change |
| :------------------------ | -------: | ------: | ------: |
| g++ (GCC) 16.2.1 20260810 |  326,691 | 521,832 | +59.7 % |
| clang version 23.1.5      |  305,664 | 421,753 | +38.0 % |

### Match with Chrome

Trees where every box is within 0.1 of Chrome 159.

| Trees   | Errata  |       Upstream |           Fork |
| :------ | :------ | -------------: | -------------: |
| flex    | none    | 5,830 (72.9 %) | 7,267 (90.8 %) |
| flex    | default | 5,627 (70.3 %) | 7,048 (88.1 %) |
| percent | none    | 3,596 (59.9 %) | 4,328 (72.1 %) |
| percent | default | 3,351 (55.9 %) | 4,019 (67.0 %) |

### Histories and results that are not finite

Of 40,000 random histories for each row.

| Trees | Errata  | Unlike a new tree, upstream | Unlike a new tree, fork | Not finite, upstream | Not finite, fork | Throws, upstream | Throws, fork | Crashes, upstream | Crashes, fork |
| :---- | :------ | --------------------------: | ----------------------: | -------------------: | ---------------: | ---------------: | -----------: | ----------------: | ------------: |
| flex  | none    |                      12,940 |                   1,070 |                    0 |                0 |                0 |            0 |                 0 |             0 |
| flex  | default |                      14,791 |                   1,113 |                    1 |                1 |                0 |            0 |                 0 |             0 |
| grid  | none    |                       9,322 |                     989 |                    0 |                0 |                0 |            0 |                 0 |             0 |
| grid  | default |                       9,819 |                   1,023 |                    0 |                0 |                0 |            0 |                 0 |             0 |
