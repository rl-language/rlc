# RUN: split-file %s %t
# RUN: not rlc %t/self.rl -o %t/out -i %stdlib 2>&1 | FileCheck %t/self.rl
# RUN: not rlc %t/other.rl -o %t/out -i %stdlib 2>&1 | FileCheck %t/other.rl

#--- self.rl
cls Ring:
    Int[Ring] values

fun main() -> Int:
    return 0
# CHECK: error: The size of an array must be a number, not the type Ring

#--- other.rl
fun main() -> Int:
    let x : Int[Float]
    return 0
# CHECK: error: The size of an array must be a number, not the type Float
