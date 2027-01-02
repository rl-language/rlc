# RUN: split-file %s %t
# RUN: rlc %t/source.rl -o %t/program%exeext -i %stdlib
# RUN: %t/program%exeext
# RUN: rlc %t/source.rl -i %stdlib --interpret
# RUN: rlc %t/source.rl -i %stdlib --format | diff %t/source.rl -
# RUN: rlc %t/source.rl -o %t/lib%sharedext -i %stdlib --shared %pyrlc_lib
# RUN: rlc %t/source.rl -o %t/wrapper.py -i %stdlib --python
# RUN: python %t/to_run.py

# The instances of a template whose arguments are written in the call have them
# in their name, since they can receive the same types.

#--- source.rl
import collections.vector

cls Dog:
  Int age

cls<T> Box:
  T value

  fun<K> tag() -> Int:
    let other : K
    if other is Dog:
      return 1
    return 2

fun<T> make() -> T:
  let result : T
  return result

fun<T> tag() -> Int:
  let other : T
  if other is Dog:
    return 1
  return 2

fun<A, B> two(A a) -> Int:
  return tag<A>() * 10 + tag<B>()

fun make_Int() -> Int:
  return 4

# the same in functions with conditions
fun<T> check(Int x) { tag<T>() == x }:
  return

fun size_of(type t) -> type:
  return t

fun<T> through() -> Int:
  let a = make<size_of(T)>()
  return tag<size_of(T)>() + tag<Vector<T>>()

fun<T...> all() -> Int:
  return 7

fun<T...> forward() -> Int:
  return all<T...>() * 2

act play(frm Int start) -> Play:
  frm total = tag<Dog>()
  while total < 10:
    act move(Int x) { x == tag<Int>() }
    total = total + x + make<Int>()

fun main() -> Int:
  let b : Box<Int>
  let c : Box<Dog>
  let d : Dog
  if b.tag<Dog>() != 1 or b.tag<Int>() != 2 or c.tag<Int>() != 2:
    return 1
  if two<Int, Dog>(3) != 21 or two<Dog, Int>(d) != 12 or two<Int, Int>(3) != 22:
    return 2
  if make<Int>() != 0 or make_Int() != 4:
    return 3
  if can check<Dog>(2) or !(can check<Dog>(1)):
    return 4
  if through<Dog>() != 3 or through<Int>() != 4:
    return 5
  if forward<Int, Dog>() != 14:
    return 6
  let p = play(1)
  if can p.move(1) or !(can p.move(2)):
    return 7
  p.move(2)
  return 0
#--- to_run.py
import wrapper

dog = wrapper.make_Dog()
assert dog.age == 0
# make_Int is a function of the program too
assert wrapper.make_Int() == 4 and wrapper.make_Int_2() == 0
assert wrapper.tag_Dog() == 1 and wrapper.tag_Vector_Dog() == 2
assert wrapper.two_Int(dog) == 12 and wrapper.two_Int(3) == 22
