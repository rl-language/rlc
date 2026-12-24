# Arrays are passed to C as pointers to the whole array. Int[2][3] is three
# arrays of two integers, so it is int64_t[3][2] in C, and an argument of
# that type is declared as int64_t (*name)[3][2].

# RUN: split-file %s %t
# RUN: rlc %t/source.rl -i %stdlib --compile -o %t/lib%libext
# RUN: rlc %t/source.rl -i %stdlib --header -o %t/header.h
# RUN: FileCheck %s --check-prefix=HEADER < %t/header.h
# RUN: clang -Werror %t/main.c %t/lib%libext -o %t/c%exeext && %t/c%exeext
# RUN: clang++ -std=c++17 -Werror %t/main.cpp %t/lib%libext -o %t/cpp%exeext && %t/cpp%exeext
# RUN: rlc %t/source.rl -i %stdlib --new-header -o %t/header.h
# RUN: FileCheck %s --check-prefix=NEW < %t/header.h
# RUN: clang -Werror %t/main.c %t/lib%libext -o %t/new%exeext && %t/new%exeext

# HEADER-DAG: int64_t cells[3][2];
# HEADER-DAG: void rl_corner__int64_t_2_3_r_int64_t(int64_t * __result, int64_t (* cells)[3][2]);
# NEW-DAG: int64_t cells[3][2];
# NEW-DAG: void rl_corner__int64_t_2_3_r_int64_t(int64_t * __result, int64_t (* cells)[3][2]);

#--- source.rl
cls Grid:
  Int[2][3] cells

  fun set_row(Int index, Int[2] row):
    self.cells[index] = row

fun make() -> Grid:
  let g : Grid
  let i = 0
  while i < 3:
    let j = 0
    while j < 2:
      g.cells[i][j] = i * 10 + j
      j = j + 1
    i = i + 1
  return g

fun corner(Int[2][3] cells) -> Int:
  return cells[2][1]

#--- main.c
#include <stdint.h>
#include <stdbool.h>
#define RLC_GET_FUNCTION_DECLS
#define RLC_GET_TYPE_DECLS
#define RLC_GET_TYPE_DEFS
#include "header.h"

int main() {
  Grid grid;
  rl_make__r_Grid(&grid);
  // the field has the layout of the Rulebook array
  if (grid.content.cells[2][1] != 21 || grid.content.cells[1][0] != 10)
    return 1;

  int64_t result = 0;
  rl_corner__int64_t_2_3_r_int64_t(&result, &grid.content.cells);
  if (result != 21)
    return 2;

  int64_t index = 1;
  int64_t row[2] = { 5, 6 };
  rl_m_set_row__Grid_int64_t_int64_t_2(&grid, &index, &row);
  if (grid.content.cells[1][0] != 5 || grid.content.cells[1][1] != 6)
    return 3;
  return 0;
}

#--- main.cpp
#include <stdint.h>
#define RLC_GET_FUNCTION_DECLS
#define RLC_GET_TYPE_DECLS
#define RLC_GET_TYPE_DEFS
#include "header.h"

int main() {
  Grid grid = make();
  int64_t index = 2;
  int64_t row[2] = { 7, 8 };
  // the C++ method takes a reference to the array
  grid.set_row(index, row);
  if (grid.content.cells[2][0] != 7 || grid.content.cells[2][1] != 8)
    return 1;
  // free functions with array arguments have no C++ overload
  int64_t result = 0;
  rl_corner__int64_t_2_3_r_int64_t(&result, &grid.content.cells);
  if (result != 8)
    return 2;
  return 0;
}
