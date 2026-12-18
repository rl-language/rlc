# RUN: split-file %s %t

# RUN: rlc %t/source.rl -o %t/lib%libext -i %stdlib --compile
# RUN: rlc %t/source.rl -o %t/header.h -i %stdlib --new-header
# RUN: clang %t/to_run.c %t/lib%libext -o %t/result%exeext
# RUN: %t/result%exeext

# RUN: rlc %t/source.rl -o %t/lib%sharedext -i %stdlib --shared --pyrlc-lib=%pyrlc_lib
# RUN: rlc %t/source.rl -o %t/wrapper.py -i %stdlib --python
# RUN: python %t/to_run.py

# RUN: rlc %t/source.rl -o %t/old_header.h -i %stdlib --header
# RUN: rlc %t/source.rl -o %t/godot.h -i %stdlib --godot
# RUN: rlc %t/source.rl -o %t/wrapper.rb -i %stdlib --ruby
# RUN: rlc %t/source.rl -o %t/wrapper.cs -i %stdlib --c-sharp
# RUN: not grep -iE "storage|is_number|grid|compile_time|type_call" %t/header.h %t/old_header.h %t/godot.h %t/wrapper.rb %t/wrapper.cs %t/wrapper.py

# Compile time functions only exist while compiling: the wrappers expose the
# functions that use them, with the types they evaluate to.

#--- source.rl
using Number = Int

fun storage(type T) -> type:
    if T is Int:
        return Float
    return Bool

fun is_number(type T) -> Bool:
    return T is Int or T is Float

fun grid(type T, Int n) -> type:
    return T[n]

fun<T> weight(T value) -> Int:
    let kept : storage(T)
    if is_number(T):
        return 10
    return 1

fun halve(storage(Number) value) -> storage(Int):
    return value / 2.0

fun sum(grid(Int, 3) values) -> Int:
    return values[0] + values[1] + values[2] + weight(1) + weight(true)

fun numeric() -> Bool:
    return is_number(Float)

#--- to_run.c
#include <stdint.h>
#include <stdbool.h>
#define RLC_GET_FUNCTION_DECLS
#define RLC_GET_TYPE_DECLS
#define RLC_GET_TYPE_DEFS
#include "./header.h"

int main() {
  double half;
  double input = 3.0;
  rl_halve__double_r_double(&half, &input);
  if (half != 1.5)
    return 1;

  int64_t values[3] = {1, 2, 3};
  int64_t total;
  // the header declares array parameters as arrays of pointers, the library
  // expects the address of the array
  rl_sum__int64_t_3_r_int64_t(&total, (int64_t **)&values);
  if (total != 17)
    return 2;

  bool numeric;
  rl_numeric__r_bool(&numeric);
  return numeric ? 0 : 3;
}

#--- to_run.py
import wrapper

assert wrapper.halve(3.0) == 1.5
assert wrapper.numeric() is True
