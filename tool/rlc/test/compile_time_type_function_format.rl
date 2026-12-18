# RUN: rlc %s --format -i %stdlib > %t.rl
# RUN: FileCheck %s --input-file %t.rl
# RUN: rlc %t.rl --format -i %stdlib | diff %t.rl -
# RUN: rlc %t.rl -o %t -i %stdlib
# RUN: %t%exeext

import collections.vector

using Number = Int

# CHECK: {{^}}fun storage(type T) -> type: # comment{{$}}
fun storage(type T) -> type: # comment
    # CHECK: {{^}}  if T is Number:{{$}}
    if T is Number:
        # CHECK: {{^}}    return Float{{$}}
        return Float
    # CHECK: {{^}}  return Vector<T>{{$}}
    return Vector<T>

# CHECK: {{^}}fun pair(type First, type Second) -> type:{{$}}
fun pair(type First, type Second) -> type:
    # CHECK: {{^}}  return storage(storage(Second)){{$}}
    return storage(storage(Second))

# CHECK: {{^}}fun takes(storage(Number) x) -> pair(Bool, Int):{{$}}
fun takes(storage(Number) x) -> pair(Bool, Int):
    # CHECK: {{^}}  let result : pair(Bool, Int){{$}}
    let result : pair(Bool, Int)
    result.append(x)
    return result

fun main() -> Int:
    let x : storage(Number)
    x = 1.5
    if takes(x).size() == 1:
        return 0
    return 1
