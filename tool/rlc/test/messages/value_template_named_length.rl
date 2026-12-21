# RUN: rlc %s -o %t --print-ir-on-failure=false --expect-fail 2>&1 | FileCheck %s

const N = 2

cls<Int K, Int[K] Items> Box:
    Bool used

# CHECK: error: expected 2 elements for Int[2], but 1 were given
using Pair = Box<N, [1]>
