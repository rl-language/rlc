# @never_inline keeps the calls to a function, also to the instances of a template
# and to methods.
# RUN: split-file %s %t
# RUN: rlc %t/calls.rl -i %stdlib -O2 --ir -o %t/calls.ll
# RUN: FileCheck %s < %t/calls.ll
# RUN: rlc %t/calls.rl -i %stdlib -O2 -o %t/calls
# RUN: %t/calls%exeext
# RUN: rlc %t/calls.rl -i %stdlib --format | FileCheck %s --check-prefix=FORMAT
# RUN: not rlc %t/unknown.rl -i %stdlib -o %t/bad 2>&1 | FileCheck %s --check-prefix=UNKNOWN
# RUN: not rlc %t/method.rl -i %stdlib -o %t/bad 2>&1 | FileCheck %s --check-prefix=METHOD
# RUN: not rlc %t/class.rl -i %stdlib -o %t/bad 2>&1 | FileCheck %s --check-prefix=CLASS
# RUN: not rlc %t/compile_time.rl -i %stdlib -o %t/bad 2>&1 | FileCheck %s --check-prefix=TIME

# CHECK-LABEL: define {{.*}}@rl_caller__
# CHECK-DAG: call {{.*}}@rl_kept__int64_t_r_int64_t
# CHECK-DAG: call {{.*}}@rl_kept_template__int64_t_int64_t_r_int64_t
# CHECK-DAG: call {{.*}}@rl_m_kept_method__CounterTint64_tT
# CHECK-DAG: call {{.*}}@rl_m_kept_in_enum__Side
# CHECK-NOT: call {{.*}}_inlined__
# CHECK: ret void

# FORMAT: @never_inline
# FORMAT-NEXT: fun kept(Int x) -> Int:
# FORMAT:      # a comment can follow the annotation
# FORMAT-NEXT: # like this one
# FORMAT-NEXT: @never_inline
# FORMAT-NEXT: fun<T> kept_template(T x, Int y) -> Int:
# FORMAT:   # of a method
# FORMAT-NEXT:   @never_inline
# FORMAT-NEXT:   fun kept_method(Int x):

# UNKNOWN: unknown.rl:1:2: error: unknown annotation, expected @classes or @never_inline
# METHOD: method.rl:4:4: error: unknown annotation, expected @never_inline
# CLASS: class.rl:2:1: error: @never_inline must be on the line before a function
# TIME: compile_time.rl:1:2: error: compile time functions are not part of the compiled program

#--- calls.rl
@never_inline
fun kept(Int x) -> Int:
  return x * 3

# a comment can follow the annotation
@never_inline # like this one
fun<T> kept_template(T x, Int y) -> Int:
  if x is Int:
    return y * 2
  return y * 7

fun is_inlined(Int x) -> Int:
  return x + 5

cls<T> Counter:
  T kind
  Int value

  # of a method
  @never_inline
  fun kept_method(Int x):
    self.value = self.value + x

enum Side:
  left
  right

  @never_inline
  fun kept_in_enum() -> Int:
    return self.value + 1

fun caller(Int x, Counter<Int> counter, Side side) -> Int:
  counter.kept_method(x)
  return kept(x) + kept_template(x, x) + is_inlined(x) + side.kept_in_enum()

fun main() -> Int:
  let counter : Counter<Int>
  if caller(2, counter, Side::right) == 19 and counter.value == 2:
    return 0
  return 1

#--- unknown.rl
@always_fast
fun main() -> Int:
  return 0

#--- method.rl
cls Some:
  Int x

  @classes
  fun a():
    return

#--- class.rl
@never_inline
cls Some:
  Int x

#--- compile_time.rl
@never_inline
fun same(type T) -> type:
  return T
