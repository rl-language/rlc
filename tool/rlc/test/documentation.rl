# The pages that rlc-doc writes from the comments of a module.
# With --library, the pages of its modules are linked to each other.
#
# RUN: split-file %s %t
# RUN: rlc-doc %t/module.rl --module-name=games.documentation --source-url=https://example.com/a.rl | FileCheck %t/page.txt
# RUN: rlc-doc %t/module.rl --undocumented | FileCheck %t/undocumented.txt
# RUN: rlc-doc --library %t/library -o %t/pages --source-url=https://example.com --entry-module=entry
# RUN: FileCheck %t/values.txt --input-file=%t/pages/values.md
# RUN: FileCheck %t/size.txt --input-file=%t/pages/shapes/size.md
# RUN: FileCheck %t/entry.txt --input-file=%t/pages/entry.md
# RUN: FileCheck %t/modules.txt --input-file=%t/pages/modules.md

#--- module.rl
# Copyright 2026 Somebody

# What the module is <about>.
#
#     let example = 1
#
# ![Example image](../images/example.png)

import string
import collections.vector

const LIMIT = 3

# Some cards.
cls<T, Int size> Pile:
  # how many there are
  Int count
  # not shown
  Int _secret

  fun first() -> Int {
    self.count > 0
  }:
    return 0

  fun _hidden():
    return

@classes
act play(frm Int players) -> Game:
  # takes a card
  act take(Int card) { card > 0 }

# Plays a phase, then can be closed.
act<T> played(frm T phase) -> Played:
  subaction* phase
  # ends it
  act close()

# A game and its end.
@classes
act played_game -> PlayedGame = played<Game>

# Doubles `x`.
fun twice(Int x) -> Int:
  return x * 2

fun twice(Float x) -> Float:
  return x * 2.0

# Changes the sign.
fun negate(Int x) -> Int:
  return -x

# Changes the sign.
fun opposite(Int x) -> Int:
  return -x

fun<T, Int size> is_stack(Pile<T, size> pile):
  return

fun<T, Int size> count(Pile<T, size> pile) -> Int:
  return pile.count

fun with_many_parameters(Int the_first_one, Int the_second_one, Int the_third_one, Int the_last_one) -> Int:
  return 0

# whether T is an Int
fun is_int(type T) -> Bool:
  return T is Int

# ---- shapes
#
# About shapes.

enum Shape:
  circle
  square

trait<T> Round:
  fun radius(T value) -> Int

using Number = Int | Float

map shape_of:
  Int -> Pile<Int, 3>
  Float, Bool -> Pile<Float, 3>

#--- page.txt
CHECK-NOT: Copyright
CHECK: # games.documentation
CHECK: What the module is \<about>.
CHECK: **Example:**
CHECK-EMPTY:
CHECK-NEXT: ```rl
CHECK-NEXT: let example = 1
CHECK-NEXT: ```
CHECK: ![Example image](../images/example.png)
CHECK: import games.documentation
CHECK: It also imports `string`, `collections.vector`.
CHECK: [Source](https://example.com/a.rl)
CHECK: ## Constants
CHECK: const LIMIT = 3
CHECK: ## Pile
CHECK: cls<T, Int size> Pile:
CHECK-NEXT: # how many there are
CHECK-NEXT: Int count
CHECK-NEXT: ```
CHECK: Some cards.
CHECK: ### Methods of Pile
CHECK: fun first() -> Int {
CHECK-NEXT: self.count > 0
CHECK-NEXT: }
CHECK-NOT: _hidden
CHECK-NOT: is_stack
CHECK: ### Functions on Pile
CHECK: fun<T, Int size> count(Pile<T, size> pile) -> Int
CHECK: ## play
CHECK: @classes
CHECK-NEXT: act play(frm Int players) -> Game:
CHECK-NEXT: # takes a card
CHECK-NEXT: act take(Int card) { card > 0 }
CHECK: `@classes` also declares `GameTake`, `AnyGameAction`, `ResumptionGameAction`.
CHECK: ## played
CHECK: act<T> played(frm T phase) -> Played:
CHECK-NEXT: # ends it
CHECK-NEXT: act close()
CHECK: ## played_game
CHECK: @classes
CHECK-NEXT: act played_game -> PlayedGame = played<Game>
CHECK-NEXT: ```
CHECK: A game and its end.
CHECK: `@classes` also declares `AnyPlayedGameAction`, `ResumptionPlayedGameAction`.
CHECK: ## Functions
CHECK: fun twice(Int x) -> Int
CHECK-NEXT: fun twice(Float x) -> Float
CHECK-NEXT: ```
CHECK: Doubles `x`.
CHECK: fun negate(Int x) -> Int
CHECK-NEXT: fun opposite(Int x) -> Int
CHECK-NEXT: ```
CHECK: Changes the sign.
CHECK: fun with_many_parameters(
CHECK-NEXT: Int the_first_one,
CHECK-NEXT: Int the_second_one,
CHECK-NEXT: Int the_third_one,
CHECK-NEXT: Int the_last_one
CHECK-NEXT: ) -> Int
CHECK: fun is_int(type T) -> Bool
CHECK: Whether T is an Int.
CHECK: ## Shapes
CHECK: About shapes.
CHECK: ### Shape
CHECK: enum Shape:
CHECK-NEXT: circle
CHECK-NEXT: square
CHECK: ### Round
CHECK: trait<T> Round:
CHECK-NEXT: fun radius(T value) -> Int
CHECK: ### Number
CHECK: using Number = Int | Float
CHECK: ### shape_of
CHECK: map shape_of:
CHECK-NEXT: Int -> Pile<Int, 3>
CHECK-NEXT: Float, Bool -> Pile<Float, 3>
CHECK-NOT: map shape_of

#--- undocumented.txt
CHECK-NOT: the module
CHECK: {{.*}}module.rl:{{[0-9]+}}: Pile: fun first() -> Int { self.count > 0 }
CHECK-NEXT: {{.*}}module.rl:{{[0-9]+}}: act play(frm Int players) -> Game
CHECK-NEXT: {{.*}}module.rl:{{[0-9]+}}: fun<T, Int size> count
CHECK-NEXT: {{.*}}module.rl:{{[0-9]+}}: fun with_many_parameters
CHECK-NEXT: {{.*}}module.rl:{{[0-9]+}}: enum Shape
CHECK-NOT: twice

#--- library/values.rl
# Values | with a size. More about them.

import shapes.size

cls Values:
  Int count

cls<T> Box:
  T content

cls Unrelated:
  Int count

enum Color:
  red
  green

fun size_of(Values values) -> Int:
  return values.count

fun<T> size_of(Box<T> box) -> Int:
  return 1

fun<Enum T> size_of(T value) -> Int:
  return 0

fun size_of(Int value) -> Int:
  return value

trait<T> Enum:
  fun as_int(T value) -> Int

#--- library/shapes/size.rl
trait<T> Sized:
  fun size_of(T value) -> Int

# has the name of the module
cls Size:
  Int size

#--- library/entry.rl
import values

fun main_of_a_program() -> Int:
  let game : Game
  return size_of(game)

#--- values.txt
CHECK: It also imports [`shapes.size`](shapes/size.md).
CHECK: [Source](https://example.com/values.rl)
CHECK: ## Values
CHECK: **Satisfies:** [`Sized`](shapes/size.md#sized).
CHECK: ### Functions on Values
CHECK: ## Box
CHECK: **Satisfies:** [`Sized`](shapes/size.md#sized).
CHECK: ## Unrelated
CHECK-NOT: Satisfies
CHECK: ## Color
CHECK: **Satisfies:** [`Enum`](#enum), [`Sized`](shapes/size.md#sized).
CHECK: ## Enum
CHECK: **Satisfied by:** [`Color`](#color).

#--- size.txt
CHECK: **Satisfied by:** [`Box`](../values.md#box), `Int`, [`Values`](../values.md#values-1), every [`Enum`](../values.md#enum).
CHECK: Has the name of the module.

#--- entry.txt
CHECK: fun main_of_a_program() -> Int

#--- modules.txt
CHECK: | [`entry`](entry.md) |  |
CHECK: | [`shapes.size`](shapes/size.md) |  |
CHECK: | [`values`](values.md) | Values \| with a size |
