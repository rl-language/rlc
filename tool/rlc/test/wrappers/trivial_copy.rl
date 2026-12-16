# RUN: split-file %s %t
# RUN: rlc %t/source.rl -i %stdlib --shared -o %t/lib%sharedext
# RUN: rlc %t/source.rl -i %stdlib --compile -o %t/lib%libext
# RUN: rlc %t/source.rl -i %stdlib --header -o %t/header.h
# RUN: clang %t/main.c %t/lib%libext -o %t/c%exeext && %t/c%exeext
# RUN: clang++ %t/main.cpp %t/lib%libext -o %t/cpp%exeext && %t/cpp%exeext
# RUN: rlc %t/source.rl -i %stdlib --new-header -o %t/header.h
# RUN: clang %t/main.c %t/lib%libext -o %t/new%exeext && %t/new%exeext
# RUN: rlc %t/source.rl -i %stdlib --python -o %t/wrapper.py
# RUN: python %t/test.py
# RUN: rlc %t/source.rl -i %stdlib --godot -o %t/godot.h
# RUN: FileCheck %s < %t/godot.h

# CHECK-DAG: static inline void rl_m_assign__Pair_Pair({{.*}}memcpy
# CHECK-DAG: static inline void rl_m_assign__Choice_Choice({{.*}}memcpy

# CHECK-DAG: static inline void rl_m_assign__Choice_int64_t({{.*}}memmove{{.*}}active_index = 1

#--- source.rl
cls Pair:
  Int x
  Int y

using Choice = Pair | Int
using Outer = Float | Choice

cls Custom:
  Int x

  fun assign(Custom other):
    self.x = other.x + 1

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
  Pair a, b;
  rl_m_init__Pair(&a);
  a.content.x = 7;
  rl_m_assign__Pair_Pair(&b, &a);
  rl_m_assign__Pair_Pair(&b, &b);
  Choice c, d;
  rl_m_init__Choice(&c);
  int64_t n = 27;
  rl_m_assign__Choice_int64_t(&c, &n);
  if (c.active_index != 1 || c.content.field1 != n) return 1;
  rl_m_assign__Choice_Pair(&c, &b);
  if (c.active_index != 0) return 2;
  rl_m_assign__Choice_Pair(&c, &c.content.field0);
  rl_m_assign__Choice_Choice(&d, &c);
  return d.content.field0.content.x != 7;
}

#--- main.cpp
#include "header.inc"
int main() {
  Pair a, b;
  a.content.x = 42;
  b = a;
  Choice c;
  c = b;
  Choice d(c);
  return d.content.field0.content.x != 42;
}

#--- test.py
import wrapper as w
p = w.Pair()
p.y = 42
copy = p.clone()
p.y = 9
assert copy.y == 42
c = w.Choice()
c.assign(copy)
d = c.clone()
outer = w.Outer()
outer.assign(c)
c.assign(12)
assert outer[w.Choice][w.Pair].y == 42
assert d[w.Pair].y == 42
d.assign(c)
assert d[int] == 12
custom = w.Custom()
custom.x = 6
assert custom.clone().x == 7
