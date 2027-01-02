# RUN: split-file %s %t
# RUN: not rlc %t/1.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/1.rl
# RUN: not rlc %t/2.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/2.rl
# RUN: not rlc %t/3.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/3.rl
# RUN: not rlc %t/4.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/4.rl
# RUN: not rlc %t/5.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/5.rl
# RUN: not rlc %t/6.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/6.rl
# RUN: not rlc %t/7.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/7.rl
# RUN: not rlc %t/8.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/8.rl
# RUN: not rlc %t/9.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/9.rl
# RUN: not rlc %t/10.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/10.rl
# RUN: not rlc %t/11.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/11.rl
# RUN: not rlc %t/12.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/12.rl
# RUN: not rlc %t/13.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/13.rl
# RUN: not rlc %t/14.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/14.rl
# RUN: not rlc %t/15.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/15.rl
# RUN: not rlc %t/16.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/16.rl
# RUN: not rlc %t/17.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/17.rl
# RUN: not rlc %t/18.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/18.rl
# RUN: not rlc %t/19.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/19.rl
# RUN: not rlc %t/20.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/20.rl
# RUN: not rlc %t/21.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/21.rl
# RUN: not rlc %t/22.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/22.rl
# RUN: not rlc %t/23.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/23.rl
# RUN: not rlc %t/24.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/24.rl
# RUN: not rlc %t/25.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/25.rl
# RUN: not rlc %t/26.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/26.rl
# RUN: not rlc %t/27.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/27.rl
# RUN: not rlc %t/28.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/28.rl
# RUN: not rlc %t/29.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/29.rl
# RUN: not rlc %t/30.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/30.rl
# RUN: not rlc %t/31.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/31.rl
# RUN: not rlc %t/32.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/32.rl
# RUN: not rlc %t/33.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/33.rl
# RUN: not rlc %t/34.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/34.rl
# RUN: not rlc %t/35.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/35.rl
# RUN: not rlc %t/36.rl -i %stdlib -o %t/out 2>&1 | FileCheck %t/36.rl
# RUN: not rlc %t/37.rl -i %stdlib -o %t/out 2>&1 | FileCheck %t/37.rl
# RUN: rlc %t/38.rl -i %stdlib -o %t/out --type-checked 2>&1 | FileCheck %t/38.rl

# The errors of template action functions and of the lines that copy them.

#--- 1.rl
import none

act pick() -> Pick:
  act choose(Int card)

act<T> round(frm T phase) -> Round:
  act skip()
  subaction phase

act r -> R = round<Pick>

act s -> S = round<Pick>
# CHECK: 1.rl:12:1: error: Round<Pick> is already declared as R
# CHECK: 1.rl:10:1: remark: Declared here
#--- 2.rl
import none

act pick() -> Pick:
  act choose(Int card)

act<T> round(frm T phase) -> Round:
  act skip()
  subaction phase

act r -> R = round<Pick, Int>
# CHECK: 2.rl:10:1: error: round has 1 template parameter, but 2 arguments were written
#--- 3.rl
import none

act pick() -> Pick:
  act choose(Int card)

act<T> round(frm T phase) -> Round:
  act skip()
  subaction phase

act r -> R = rund<Pick>
# CHECK: 3.rl:10:14: error: No known template action function named rund
#--- 4.rl
import none

act pick() -> Pick:
  act choose(Int card)

act<T> round(frm T phase) -> Round:
  act skip()
  subaction phase

act r -> R = pick<Int>
# CHECK: 4.rl:10:14: error: pick has no template parameters
# CHECK: 4.rl:3:1: remark: Declared here
#--- 5.rl
import none

act pick() -> Pick:
  act choose(Int card)

act<T> round(frm T phase) -> Round:
  act skip()
  subaction phase

fun<T> f(T x):
  return

act r -> R = f<Int>
# CHECK: 5.rl:13:14: error: f is not an action function
# CHECK: 5.rl:10:1: remark: Declared here
#--- 6.rl
import none

act pick() -> Pick:
  act choose(Int card)

act<T> round(frm T phase) -> Round:
  act skip()
  subaction phase

act r -> R = round<Bot>
# CHECK: 6.rl:10:20: error: No known type named Bot
#--- 7.rl
import none

act pick() -> Pick:
  act choose(Int card)

act<T> round(frm T phase) -> Round:
  act skip()
  subaction phase

act r -> R = round<3>
# CHECK: 7.rl:10:20: error: the parameter T of round expects a type, not the value 3
#--- 8.rl
import none

act pick() -> Pick:
  act choose(Int card)

act<T> round(frm T phase) -> Round:
  act skip()
  subaction phase

fun f():
  let x = round<Int>(3)
# CHECK: 8.rl:11:11: error: round<Int> does not exist, declare it with a line as act NAME -> TYPE = round<Int>
#--- 9.rl
import none

act pick() -> Pick:
  act choose(Int card)

act<T> round(frm T phase) -> Round:
  act skip()
  subaction phase

fun f(Round<Int> x):
  return
# CHECK: 9.rl:10:1: error: round<Int> does not exist, declare it with a line as act NAME -> TYPE = round<Int>
#--- 10.rl
import none

act pick() -> Pick:
  act choose(Int card)

act<T> round(frm T phase) -> Round:
  act skip()
  subaction phase

act r -> Pick = round<Pick>
# CHECK: 10.rl:10:1: error: User defined type clashes with implicit action type Pick
# CHECK: 10.rl:3:1: remark: Type declared here
#--- 11.rl
import none

act pick() -> Pick:
  act choose(Int card)

act<T> round(frm T phase) -> Round:
  act skip()
  subaction phase

act r -> R = round<Pick>

cls R:
  Int x
# CHECK: 11.rl:10:1: error: User defined type clashes with implicit action type R
# CHECK: 11.rl:12:1: remark: Type declared here
#--- 12.rl
import none

act pick() -> Pick:
  act choose(Int card)

act<T> round(frm T phase) -> Round:
  act skip()
  subaction phase

act r -> R = round<Pick>

act r(frm Pick phase) -> R2:
  act skip()
# CHECK: 12.rl:12:1: error: Redefinition of action function named r
#--- 13.rl
act<T> round(frm T phase) -> Round:
  subaction phase

act r -> R = round<Int>
# CHECK: 13.rl:4:1: error: r has no actions: round has none of its own, and neither do its arguments
#--- 14.rl
act pick() -> Pick:
  act choose(Int card)

act<T> round(frm T phase) -> Round:
  act choose(Bool x)
  subaction phase

act r -> R = round<Pick>
# CHECK: 14.rl:2:3: error: Multiple definitions of actions with same name but different argument types
# CHECK: 14.rl:5:3: remark: previous type was (R, Bool) -> Void
# CHECK: 14.rl:2:3: remark: current type is (R, Int) -> Void
# CHECK: 14.rl:8:1: remark: in r, declared here
#--- 15.rl
act pick() -> Pick:
  act choose(Int card)

act<T> round(frm T phase) -> Round:
  act skip()
  subaction(true) phase

act r -> R = round<Pick>
# CHECK: 15.rl:6:3: error: forwarded arg type missmatch, expected: Int got Bool
# CHECK: 15.rl:8:1: remark: in r, declared here
#--- 16.rl
act pick() -> Pick:
  act choose(Int card)

act<A, B> round(frm A a, frm B b) -> Round:
  act skip()
  subaction* a, b

act r -> R = round<Pick, Pick>
# CHECK: 16.rl:6:3: error: subaction* cannot list two frames of the same type Pick
# CHECK: 16.rl:8:1: remark: in r, declared here
#--- 17.rl
act<A> round(frm A a) -> Round:
  act skip()
  subaction* a, a
# CHECK: 17.rl:3:3: error: subaction* cannot list two frames of the same type A
#--- 18.rl
act<A> round(frm A a) -> Round:
  act skip()
  let x = foo(a)
# CHECK: 18.rl:3:11: error: Could not find matching function foo(A)
#--- 19.rl
act<A> round(A a) -> Round:
  act skip()
  subaction a
# CHECK: 19.rl:1:1: error: Action function argument declared as a local variable, but it is used in different actions. Rewrite it as frm <name> if this was intended, this will move it to the action frame.
#--- 20.rl
act<Int N> round() -> Round:
  act skip()
# CHECK: 20.rl:1:1: error: template parameters of action functions can only be types, N is not
#--- 21.rl
@classes
act<A> round(frm A a) -> Round:
  act skip()
# CHECK: 21.rl:2:1: error: @classes cannot be on a template action function, write it before each act NAME -> Type = template<...> that needs them
#--- 22.rl
act<A> round(frm A a) -> Round:
  let x = 3
# CHECK: 22.rl:1:1: error: Actions cannot have 0 actions, turn it into a function instead
#--- 23.rl
trait<T> Widget:
  fun draw(T x)

act<Widget T> round(frm T a) -> Round:
  act skip()
  a.draw()

act r -> R = round<Int>
# CHECK: 23.rl:6:4: error: Could not find matching function draw(Int)
# CHECK: 23.rl:8:1: remark: in r, declared here, because Int does not implement the trait Widget
#--- 24.rl
act<A> round(frm A a) -> Round:
  act skip()
  let x : AnyRoundAction
# CHECK: 24.rl:3:11: error: No known type named AnyRoundAction
#--- 25.rl
act round(frm Int a) -> Round:
  act skip()
  subaction a
# CHECK: 25.rl:3:3: error: Subaction statement must refer to a action, not a Int
#--- 26.rl
act<T> round(frm T a, frm Int b) -> Round:
  act skip()
  subaction b
# CHECK: 26.rl:3:3: error: Subaction statement must refer to a action, not a Int
#--- 27.rl
act<T> round(frm T a) -> Round:
  act skip()
  subaction* x = round<T>(a)
# CHECK: 27.rl:1:1: error: Found recursive call path involving Action Declaration. This is not allowed since would actions frame of infinite size
#--- 28.rl
act<T> a(frm T x) -> A:
  act skip()

act<T> a(frm T x) -> B:
  act skip()
# CHECK: 28.rl:4:1: error: Redefinition of template action function named a
# CHECK: 28.rl:1:1: remark: Previous definition here
#--- 29.rl
act<T> a(frm T x) -> A:
  act skip()

act<T> b(frm T x) -> A:
  act skip()
# CHECK: 29.rl:4:1: error: Multiple definition of class A
# CHECK: 29.rl:1:1: remark: Previous definition
#--- 30.rl
act pick() -> Pick:
  act choose(Int card)

act<T> round(frm T a) -> Round:
  act skip()
  subaction a

using M = Pick | Int

act r -> R = round<M>
# CHECK: 30.rl:6:3: error: Subaction statement must refer to a action, not a M
# CHECK: 30.rl:10:1: remark: in r, declared here
#--- 31.rl
act<T...> round(frm Int a) -> Round:
  act skip()
# CHECK: 31.rl:1:1: error: the template parameters of an action function can only be types
#--- 32.rl
trait<T> Widget:
  fun draw(T x)

act<Widget T> round(frm T a) -> Round:
  act skip()

act r -> R = round<Int>
# CHECK: 32.rl:7:1: error: Int does not implement the trait Widget
#--- 33.rl
import range
act pick() -> Pick:
  act choose(Int card)

act<T> round(frm T phase) -> Round:
  for i in range(3):
    subaction phase
  act skip()

act r -> R = round<Int>

act q -> Q = round<Pick>

fun main() -> Int:
  let x = q(pick())
  return 0
# CHECK: 33.rl:6:9: warning: this loop has no actions in r
# CHECK: 33.rl:10:1: remark: r is declared here
# CHECK: 33.rl:6:9: error: At the moment actions inside for loops are not allowed, rewrite it as a while loop. In the future they will be supported
# CHECK: 33.rl:12:1: remark: in q, declared here
#--- 34.rl
import range

act pick() -> Pick:
  act choose(Int card)

act round() -> Round:
  frm sum = 0
  for i in range(3):
    subaction* p = pick()
    sum = sum + i
  act skip()

fun main() -> Int:
  let x = round()
  x.choose(1)
  x.choose(1)
  if can x.skip():
    return 1
  x.choose(1)
  if !can x.skip():
    return 2
  x.skip()
  return x.sum - 3
# CHECK: 34.rl:8:9: error: At the moment actions inside for loops are not allowed, rewrite it as a while loop. In the future they will be supported
#--- 35.rl
act play() -> Play:
  actions:
    let x = 3
    act move()
# CHECK: 35.rl:3:5: error: each option of an actions statement must start with an act
#--- 36.rl
act<T> round(frm T a) -> Round:
  act skip()

act r -> R = round<Int>

fun<T> g(T x):
  let y = round<T>(x)
  y.skip()

fun main() -> Int:
  g(true)
  return 0
# CHECK: 36.rl:7:11: error: round<Bool> does not exist, declare it with a line as act NAME -> TYPE = round<Bool>
#--- 37.rl
act<T> round(frm T a) -> Round:
  act skip()

act r -> R = round<Int>

fun<T> h(T x):
  let z : Round<T>

fun main() -> Int:
  h(1.0)
  return 0
# CHECK: 37.rl:7:11: error: round<Float> does not exist, declare it with a line as act NAME -> TYPE = round<Float>
# CHECK: 37.rl:6:1: remark: in the instantiation of h
#--- 38.rl
import none

act pick() -> Pick:
  act choose(Int card)

act<T> round(frm T phase) -> Round:
  act skip()
  subaction phase

act<T> many(frm T phase) -> Many:
  act go()
  frm i = 0
  while i < 3:
    subaction phase
    i = i + 1

act r -> R = many<Int>
# CHECK: 38.rl:13:3: warning: this loop has no actions in r
# CHECK: 38.rl:17:1: remark: r is declared here
