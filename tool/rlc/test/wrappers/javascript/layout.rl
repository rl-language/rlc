# REQUIRES: has_wasm
# RUN: split-file %s %t
# RUN: %wasm_build %t/source.rl %t/out
# RUN: rlc %t/source.rl -i %stdlib --new-header -o %t/out/game.h
# RUN: %wasm_layout_check %t/out | FileCheck %s

# The sizes and offsets the JavaScript wrapper uses match those clang
# computes for the C header of the program, compiled for WebAssembly, where
# pointers take 4 bytes.

# CHECK-NOT: !!
# CHECK: Pointers.tag 16 / C Pointers.tag 16
# CHECK: WithPointer.b 4 / C WithPointer.b 4
# CHECK: WithPointer.after 8 / C WithPointer.after 8
# CHECK: WithVector.flag 32 / C WithVector.flag 32
# CHECK-NOT: !!
# CHECK: checked {{[0-9]+}} sizes and offsets

#--- source.rl
import collections.vector
import string
import bounded_arg

# padding between small and large fields
cls Mixed:
    Byte b
    Int i
    Bool flag
    Float f
    Byte last

# pointers are 4 bytes in WebAssembly, so the fields after them move
cls WithPointer:
    OwningPtr<Int> p
    Byte b
    Int after

cls WithVector:
    Byte b
    Vector<Int> numbers
    Bool flag

cls WithString:
    Bool flag
    String text
    Byte b

cls Nested:
    Byte b
    Mixed inner
    Mixed[3] many
    Byte[5] bytes
    Int[2][3] grid

cls Empty:
    Int unused

cls OnlyBytes:
    Byte a
    Byte b
    Byte c

using Small = Byte | Bool
using Mixed1 = Int | Byte
using Pointers = WithPointer | Byte[12]
using Big = Nested | Int
using Deep = Small | Mixed1 | Pointers

cls WithAlternatives:
    Byte b
    Small small
    Mixed1 mixed
    Pointers pointers
    Deep deep
    Big[2] bigs

enum Color:
    red
    green

cls WithEnum:
    Byte b
    Color color
    BInt<0, 5> bounded

act game() -> Game:
    frm alternatives : WithAlternatives
    frm counter = 0
    act step(BInt<0, 3> amount)
    counter = counter + amount.value

fun use(Mixed m, WithPointer p, WithVector v, WithString s, Nested n, Empty e, OnlyBytes o, WithEnum w) -> Int:
    return 0
