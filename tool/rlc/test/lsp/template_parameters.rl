# RUN: split-file %s %t
# RUN: rlc-lsp --annotated %t/act.rl -i %stdlib | FileCheck %t/act.rl
# RUN: rlc-lsp --annotated %t/fun.rl -i %stdlib | FileCheck %t/fun.rl
# RUN: rlc-lsp --annotated %t/cls.rl -i %stdlib | FileCheck %t/cls.rl
# RUN: rlc-lsp --annotated %t/valid.rl -i %stdlib | FileCheck %t/valid.rl

# What can be written before the name of a template parameter.

#--- act.rl
trait<T> Deck:
    fun draw(T deck) -> Int

# it cannot be used without its first parameter
trait<Value, T> Holder:
    fun held(T holder) -> Value

cls Ring:
    Int next

act<De
#     ^ completion
# CHECK: completion
# CHECK-NEXT: Deck
# CHECK-NEXT: Later
# CHECK-NOT: {{.}}

trait<T> Later:
    fun later(T self)

trait<Value, T> LaterHolder:
    fun later_held(T self) -> Value

#--- fun.rl
trait<T> Deck:
    fun draw(T deck) -> Int

enum Side:
    left
    right

cls Ring:
    Int next

cls<T> Box:
    T content

using Number = Int

fun<Int N, De
#            ^ completion
# CHECK: completion
# CHECK-NEXT: Deck
# CHECK-NEXT: Function
# CHECK-NEXT: StringLiteral
# CHECK-NEXT: Int
# CHECK-NEXT: Byte
# CHECK-NEXT: Float
# CHECK-NEXT: Bool
# CHECK-NOT: Box
# CHECK-DAG: Side
# CHECK-DAG: Ring
# CHECK-DAG: Number
# CHECK-NOT: Box

#--- cls.rl
trait<T> Deck:
    fun draw(T deck) -> Int

cls<
#   ^ completion
# CHECK: completion
# CHECK-NEXT: Deck
# CHECK-NEXT: Exactly

#--- valid.rl
trait<T> Deck:
    fun draw(T deck) -> Int

fun<Deck T> take(T deck) -> Int:
#     ^ completion
# CHECK: completion
# CHECK-NEXT: Deck
# CHECK-NEXT: Function
    return draw(deck)

fun main() -> Int:
    return 0
