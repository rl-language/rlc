# RUN: rlc %s -i %stdlib -o %t
# RUN: %t%exeext | FileCheck %s
# RUN: rlc %s -i %stdlib --ir -o %t.ll
# RUN: FileCheck %s --check-prefix=IR --implicit-check-not=rl_m_assign__Quiet_Quiet --implicit-check-not=rl_m_assign__Loud_Loud < %t.ll

import serialization.print

cls<Int low> Bounded:
  Int value

  fun init():
    self.value = low

using Quiet = Bounded<3> | Int

cls Loud:
  Int value

  fun init():
    print("init")
    self.value = 19

using WithEffect = Int | Loud

# IR: define {{.*}}@rl_m_assign__WithEffect_WithEffect
# CHECK-COUNT-3: init
# CHECK-NEXT: end
fun main() -> Int:
  let p : Bounded<3>
  if p.value != 3:
    return 1
  p.value = 8
  let a : Quiet
  let b : Quiet
  a = 9
  a = p
  b = a
  if b is Bounded<3>:
    if b.value != 8:
      return 2
  else:
    return 3

  let l : Loud
  l.value = 7
  let x : WithEffect
  let y : WithEffect
  x = l
  y = x
  y = x
  if y is Loud:
    if y.value != 7:
      return 4
  else:
    return 5
  print("end")
  return 0
