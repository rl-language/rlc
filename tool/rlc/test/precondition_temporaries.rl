# RUN: rlc %s -o %t -i %stdlib --sanitize && %t%exeext | FileCheck %s
# UNSUPPORTED: interpret

# temporaries created by preconditions are destroyed once the condition is
# computed, both in functions and in action statements
import string
import serialization.print

fun make(Int x) -> String:
    return to_string(x)

fun valid(Int x) -> Int { make(x).not_equal("0") }:
    return x

act play() -> Game:
    frm total = 0
    while total < 3:
        act add(Int value) { make(value).not_equal("0") }
        total = total + value

fun main() -> Int:
    # CHECK: 3
    print(valid(3))
    # CHECK-NEXT: false
    print(can valid(0))

    let game = play()
    # CHECK-NEXT: true
    print(can game.add(1))
    game.add(1)
    game.add(2)
    # CHECK-NEXT: 3
    print(game.total)
    return 0
