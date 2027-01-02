# RUN: split-file %s %t
# RUN: rlc-lsp --annotated %t/act.rl -i %stdlib | FileCheck %t/act.rl
# RUN: rlc-lsp --annotated %t/fun.rl -i %stdlib | FileCheck %t/fun.rl
# RUN: rlc-lsp --annotated %t/cls.rl -i %stdlib | FileCheck %t/cls.rl
# RUN: rlc-lsp --annotated %t/valid.rl -i %stdlib | FileCheck %t/valid.rl
# RUN: rlc-lsp --annotated %t/arguments.rl -i %stdlib | FileCheck %t/arguments.rl
# RUN: rlc-lsp --annotated %t/member.rl -i %stdlib | FileCheck %t/member.rl
# RUN: rlc-lsp --annotated %t/half.rl -i %stdlib | FileCheck %t/half.rl

# What can be written before the name of a template parameter.

#--- act.rl
trait<T> Deck:
    fun draw(T deck) -> Int

# written as Holder<Int> T
trait<Value, T> Holder:
    fun held(T holder) -> Value

cls Ring:
    Int next

act<De
#     ^ completion
# CHECK: completion
# CHECK-NEXT: Deck
# CHECK-NEXT: Holder
# CHECK-NEXT: Later
# CHECK-NEXT: LaterHolder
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

# a class cannot ask for a trait with parameters
trait<Value, T> Holder:
    fun held(T holder) -> Value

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

#--- arguments.rl
trait<Value, T> Deck:
    fun draw(T deck) -> Value

cls Ring:
    Int next

    fun draw() -> Int:
        return self.next

cls Coin:
    Int side

cls Card:
    Int face

fun<Deck<Card> T> take(T deck) -> Int:
#    ^ definition
# CHECK: definition
# CHECK-NEXT: `trait<Value, T> Deck:`
#           ^ definition
# CHECK: definition
# CHECK-NEXT: `cls Card:`
    let card = deck.draw()
    return card.face
#               ^ completion
# CHECK: completion
# CHECK-NEXT: face

fun main() -> Int:
    return 0

#--- member.rl
trait<Value, T> Deck:
    fun draw(T deck) -> Value

cls Card:
    Int face

fun<Deck<Card> T> take(T deck) -> Int:
    let card = deck.
#                   ^ completion
# CHECK: completion
# CHECK-NEXT: draw (T:Deck<Card>) -> Card
    return 0

#--- half.rl
trait<Value, T> Deck:
    fun draw(T deck) -> Value

cls Ring:
    Int next

fun<Deck<Ri
#          ^ completion
# CHECK: completion
# CHECK: Ring
