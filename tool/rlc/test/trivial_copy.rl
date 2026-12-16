# RUN: rlc %s -i %stdlib -o %t
# RUN: %t%exeext
# RUN: rlc %s -i %stdlib -O2 -o %t
# RUN: %t%exeext
# RUN: rlc %s -i %stdlib --ir -o %t.ll
# RUN: FileCheck %s --implicit-check-not=rl_m_assign__Point_Point --implicit-check-not=rl_m_assign__Shape_Shape --implicit-check-not=rl_m_assign__Shape_Point --implicit-check-not=rl_m_assign__Shape_int64_t --implicit-check-not=rl_m_assign__Drawing_Drawing < %t.ll

cls Point:
  Int x
  Int y

using Shape = Point | Int

cls Drawing:
  Shape[2] shapes

cls<T> Counted:
  Int value

  fun assign(Counted<T> other):
    self.value = other.value + 1

cls Owned:
  Counted<Int> counter

# CHECK-DAG: define {{.*}}@rl_m_assign__Owned_Owned
# CHECK-DAG: call void @llvm.memmove
fun<T> copy_into(T dest, T source):
  dest = source

fun<T> copy_into_shape(T dest, Point source):
  dest = source

fun main() -> Int:
  let a : Drawing
  let b : Drawing
  let p : Point
  p.x = 7
  copy_into_shape(a.shapes[0], p)
  a.shapes[1] = 9
  copy_into(b, a)
  copy_into(b, b)
  a.shapes[0] = 4
  ref first = b.shapes[0]
  if first is Point:
    if first.x != 7:
      return 1
  else:
    return 2
  ref second = b.shapes[1]
  if second is Int:
    if second != 9:
      return 3
  else:
    return 4
  let src : Owned
  let dst : Owned
  copy_into(dst, src)
  return dst.counter.value - 1
