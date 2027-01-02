# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext
# RUN: rlc %s -i %stdlib --interpret
# RUN: rlc %s --format -i %stdlib | diff %s -

import collections.vector
import string

trait<T> Named:
  fun name_of(T self) -> Int

cls Cat:
  Int lives

cls Dog:
  Int age

fun name_of(Cat self) -> Int:
  return 1

fun name_of(Dog self) -> Int:
  return 2

enum Color:
  red
  blue

cls<T> Holder:
  T value

  fun<K> as_other() -> K:
    let other : K
    return other

  fun get_twice() -> T:
    return self.value

# only in the result
fun<T> make() -> T:
  let result : T
  return result

# only in the body
fun<Named T> name() -> Int:
  let value : T
  return name_of(value)

# the first is written and the second is deduced
fun<To, From> convert(From value) -> To:
  let result : To
  if value is Int:
    if result is Float:
      result = float(value)
  return result

fun<To, From> keeps_both(From value) -> Int:
  let to : To
  let from : From
  let result = 0
  if to is Cat:
    result = result + 1
  if from is Dog:
    result = result + 10
  return result

# values
fun<Int N> size() -> Int:
  return N

fun<Color C> color() -> Int:
  return C.value

fun<Function F> apply(Int x) -> Int:
  let result = F(x)
  if result is Int:
    return result
  return 0

fun double_of(Int x) -> Int:
  return x * 2

fun<T...> count() -> Int:
  let pack : Pack<T...>
  let result = 0
  for field of pack:
    result = result + 1
  return result

fun<First, T...> first_and(Int x) -> Int:
  return x + count<T...>()

cls<T...> Pack:
  T fields...

# from a template to another
fun<Named T> forward() -> Int:
  return name<T>() * 10 + name<Cat>()

fun<Named T> nested() -> Int:
  let holder = make<Holder<T>>()
  return name_of(holder.get_twice())

# the one written is the one that is deduced too
fun<T> same(T value) -> T:
  return value

fun<Named T> positive(Int x) -> Int { x > 0 }:
  let value : T
  return name_of(value)

# chosen by the types of the arguments
fun<T> pick(Int x) -> Int:
  return 1

fun<T, K> pick(Float x) -> Int:
  return 2

fun pick(Bool x) -> Int:
  return 3

fun<T> recursive(Int depth) -> Int:
  if depth == 0:
    return 0
  return 1 + recursive<T>(depth - 1)

fun main() -> Int:
  if name_of(make<Cat>()) != 1 or name_of(make<Dog>()) != 2:
    return 1
  if name<Cat>() != 1 or name<Dog>() != 2:
    return 2
  if convert<Float>(3) != 3.0:
    return 3
  if keeps_both<Cat>(make<Dog>()) != 11 or keeps_both<Dog, Cat>(make<Cat>()) != 0:
    return 4
  if size<3>() != 3 or size<-4>() != -4:
    return 5
  if color<blue>() != 1 or color<Color::red>() != 0:
    return 6
  if apply<double_of>(4) != 8:
    return 7
  if count<Int, Cat, Dog>() != 3 or count<>() != 0:
    return 8
  if first_and<Int>(4) != 4 or first_and<Int, Cat, Dog>(4) != 6:
    return 9
  if forward<Dog>() != 21 or nested<Dog>() != 2 or nested<Cat>() != 1:
    return 10
  let holder : Holder<Int>
  if name_of(holder.as_other<Cat>()) != 1 or name_of(holder.as_other<Dog>()) != 2:
    return 11
  if same<Int>(3) != same(3):
    return 12
  if can positive<Cat>(0) or !(can positive<Dog>(1)):
    return 13
  if pick<Cat>(1) != 1 or pick<Cat, Dog>(1.0) != 2 or pick(true) != 3:
    return 14
  if recursive<Cat>(3) != 3:
    return 15
  let list = make<Vector<Int>>()
  list.append(4)
  if list.size() != 1 or make<Int[3]>()[2] != 0:
    return 16
  # these are comparisons
  let a = 1
  let b = 2
  let c = 3
  if !(a < b) or a < b and b > (c) or (a < b) == (b > (c)):
    return 17
  return 0
