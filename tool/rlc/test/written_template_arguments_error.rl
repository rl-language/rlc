# RUN: split-file %s %t
# RUN: not rlc %t/1.rl -i %stdlib -i %t --type-checked 2>&1 | FileCheck %t/1.rl
# RUN: not rlc %t/2.rl -i %stdlib -i %t --type-checked 2>&1 | FileCheck %t/2.rl
# RUN: not rlc %t/3.rl -i %stdlib -i %t --type-checked 2>&1 | FileCheck %t/3.rl
# RUN: not rlc %t/4.rl -i %stdlib -i %t --type-checked 2>&1 | FileCheck %t/4.rl
# RUN: not rlc %t/5.rl -i %stdlib -i %t --type-checked 2>&1 | FileCheck %t/5.rl
# RUN: not rlc %t/6.rl -i %stdlib -i %t --type-checked 2>&1 | FileCheck %t/6.rl
# RUN: not rlc %t/7.rl -i %stdlib -i %t --type-checked 2>&1 | FileCheck %t/7.rl
# RUN: not rlc %t/8.rl -i %stdlib -i %t --type-checked 2>&1 | FileCheck %t/8.rl
# RUN: not rlc %t/9.rl -i %stdlib -i %t --type-checked 2>&1 | FileCheck %t/9.rl
# RUN: not rlc %t/10.rl -i %stdlib -i %t --type-checked 2>&1 | FileCheck %t/10.rl
# RUN: not rlc %t/11.rl -i %stdlib -i %t --type-checked 2>&1 | FileCheck %t/11.rl
# RUN: not rlc %t/12.rl -i %stdlib -i %t --type-checked 2>&1 | FileCheck %t/12.rl
# RUN: not rlc %t/13.rl -i %stdlib -i %t --type-checked 2>&1 | FileCheck %t/13.rl
# RUN: not rlc %t/14.rl -i %stdlib -i %t --type-checked 2>&1 | FileCheck %t/14.rl
# RUN: not rlc %t/15.rl -i %stdlib -i %t --type-checked 2>&1 | FileCheck %t/15.rl
# RUN: not rlc %t/16.rl -i %stdlib -i %t --type-checked 2>&1 | FileCheck %t/16.rl
# RUN: not rlc %t/17.rl -i %stdlib -i %t --type-checked 2>&1 | FileCheck %t/17.rl

# A wrong template argument is an error at the argument, and a missing one says
# how to write it.

#--- shared.rl
trait<T> Named:
  fun name_of(T self) -> Int

fun<T> make() -> T:
  let result : T
  return result

fun<Named T> name() -> Int:
  return 1

fun<Int N> size_of() -> Int:
  return N

fun<To, From> keeps(From value) -> Int:
  return 1

enum Color:
  red
  blue

fun<Color C> color() -> Int:
  return C.value

fun<Function F> apply(Int x) -> Int:
  return 1

fun plain(Int x) -> Int:
  return x

fun lookup(type t) -> type:
  return t

cls<T> Box:
  T value

  fun<K> as() -> K:
    let other : K
    return other

#--- 1.rl
import shared

fun main() -> Int:
  let x = make()
  return 0
# CHECK: {{.*}}T is, so write it in the call: make<T>(...)

#--- 2.rl
import shared

fun main() -> Int:
  let x = make<Int, Float>()
  return 0
# CHECK: 2.rl:4:16: error: make has 1 template parameter, but 2 arguments were written

#--- 3.rl
import shared

fun main() -> Int:
  let x = make<Nope>()
  return 0
# CHECK: 3.rl:4:16: error: No known type named Nope

#--- 4.rl
import shared

fun main() -> Int:
  let x = make<lookup(Nope)>()
  return 0
# CHECK: 4.rl:4:16: error: No known type named Nope

#--- 5.rl
import shared

fun main() -> Int:
  let x = make<3>()
  return 0
# CHECK: 5.rl:4:16: error: the parameter T of make expects a type, not the value 3

#--- 6.rl
import shared

fun main() -> Int:
  let x = name<Int>()
  return 0
# CHECK: 6.rl:4:16: error: Int is not a Named, so it cannot be an argument of name

#--- 7.rl
import shared

fun main() -> Int:
  let x = size_of<Int>()
  return 0
# CHECK: 7.rl:4:19: error: the parameter N of size_of expects a value of type Int, not the type Int

#--- 8.rl
import shared

fun main() -> Int:
  let x = keeps(3)
  return 0
# CHECK: {{.*}}so write it in the call: keeps<To>(...)

#--- 9.rl
import shared

fun main() -> Int:
  let x = keeps<Int, Float>(3)
  return 0
# CHECK: 9.rl:4:11: error: Could not find matching function keeps<Int, Float>(Int)

#--- 10.rl
import shared

fun main() -> Int:
  let x = color<green>()
  return 0
# CHECK: 10.rl:4:17: error: the enum Color has no member green

#--- 11.rl
import shared

fun main() -> Int:
  let x = apply<nope>(1)
  return 0
# CHECK: 11.rl:4:17: error: unknown free function nope

#--- 12.rl
import shared

fun main() -> Int:
  let x = plain<Int>(1)
  return 0
# CHECK: 12.rl:4:17: error: plain is not a template, it takes no template arguments

#--- 13.rl
import shared

fun main() -> Int:
  let x = lookup<Int>(1)
  return 0
# CHECK: it receives types as arguments, as in lookup(Int)

#--- 14.rl
import shared

fun main() -> Int:
  let b : Box<Int>
  let c = b.as()
  return 0
# CHECK: {{.*}}so write it in the call: as<K>(...)

#--- 15.rl
import shared

fun main() -> Int:
  let b : Box<Int>
  let c = b.as<Int, Float>()
  return 0
# CHECK: 15.rl:5:16: error: as has 1 template parameter, but 2 arguments were written

#--- 16.rl
import shared

fun main() -> Int:
  let x = nope<Int>()
  return 0
# CHECK: 16.rl:4:11: error: Could not find matching function nope<Int>()

#--- 17.rl
import shared

fun main() -> Int:
  let x = make<Box>()
  return 0
# CHECK: 17.rl:4:16: error: use of template type without explicit template arguments
