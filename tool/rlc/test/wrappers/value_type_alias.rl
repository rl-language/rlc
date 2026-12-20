# RUN: split-file %s %t
# RUN: rlc %t/source.rl -i %stdlib --shared -o %t/lib%sharedext
# RUN: rlc %t/source.rl -i %stdlib --compile -o %t/lib%libext
# RUN: rlc %t/source.rl -i %stdlib --header -o %t/header.h
# RUN: clang %t/main.c %t/lib%libext -o %t/c%exeext && %t/c%exeext
# RUN: clang++ -x c++ %t/main.c -x none %t/lib%libext -o %t/cpp%exeext && %t/cpp%exeext
# RUN: rlc %t/source.rl -i %stdlib --new-header -o %t/header.h
# RUN: clang %t/main.c %t/lib%libext -o %t/new%exeext && %t/new%exeext
# RUN: rlc %t/source.rl -i %stdlib --python -o %t/wrapper.py
# RUN: python %t/test.py
# RUN: FileCheck %s < %t/wrapper.py

# a class instantiated with values takes the name of its using declaration in
# wrappers and symbols, in place of the long name its values make
# CHECK: class Turn(ctypes.Structure):
# CHECK-NOT: Turn = Turn
# CHECK: IntBox = BoxTint64_tT

#--- source.rl
cls Text:
  StringLiteral prefix

cls<Text T> Label:
  Int x

cls<T> Box:
  Int y

using Turn = Label<Text{prefix: "player "}>
using IntBox = Box<Int>

fun read(Turn t, IntBox b) -> Int:
  return t.x + b.y

#--- header.inc
#include <stdint.h>
#include <stdbool.h>
#define RLC_GET_FUNCTION_DECLS
#define RLC_GET_TYPE_DECLS
#define RLC_GET_TYPE_DEFS
#include "header.h"

#--- main.c
#include "header.inc"
int main(void) {
  Turn t;
  IntBox b;
  rl_m_init__Turn(&t);
  rl_m_init__BoxTint64_tT(&b);
  t.content.x = 3;
  b.content.y = 4;
  int64_t result;
  rl_read__Turn_BoxTint64_tT_r_int64_t(&result, &t, &b);
  return result != 7;
}

#--- test.py
import wrapper as w
t = w.Turn()
t.x = 3
b = w.IntBox()
b.y = 4
assert w.read(t, b) == 7
