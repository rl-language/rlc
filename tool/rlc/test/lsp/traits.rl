# RUN: split-file %s %t
# RUN: rlc %t/valid.rl --type-checked -i %stdlib -o %t/checked
# RUN: rlc-lsp --annotated %t/valid.rl -i %stdlib | FileCheck %t/valid.rl
# RUN: rlc-lsp --annotated %t/unfinished.rl -i %stdlib | FileCheck %t/unfinished.rl
# RUN: rlc-lsp --annotated %t/later.rl -i %stdlib | FileCheck %t/later.rl

# A template argument is completed with what its parameter accepts.

#--- valid.rl
enum Side:
    left
    right

trait<T> Loud:
    fun noise(T self) -> Int

trait<T> Tame:
    fun pet(T self)

cls Dog:
    Int age

fun noise(Dog dog) -> Int:
    return 1

# a function of the class implements the trait too
cls Wolf:
    Int age
    fun noise() -> Int:
        return 1

# not with other arguments
cls Rock:
    Int weight
    fun noise(Int volume) -> Int:
        return 1

cls<T> Crate:
    T content

fun<Loud T> noise(Crate<T> crate) -> Int:
    return 1

# every loud type is tame
fun<Loud T> pet(T animal):
    return

using Puppy = Dog
using Stone = Rock

cls<Loud T> Cage:
    T animal

cls<Tame T> Lap:
    T animal

cls<Int N, Loud... Ts> Zoo:
    Int a

cls<Exactly<Crate> T> Truck:
    T load

cls<Side S, Bool B> Sided:
    Int a

const many = 5

using A = Cage<Dog>
#              ^ completion
# CHECK: completion
# CHECK-NOT: {{^ *}}{{Int|Rock|Stone|Cage|Side|many}}
# CHECK: {{^ *}}Dog
# CHECK-NOT: {{^ *}}{{Int|Rock|Stone|Cage|Side|many}}
# CHECK: {{^ *}}Wolf
# CHECK-NOT: {{^ *}}{{Int|Rock|Stone|Cage|Side|many}}
# CHECK: {{^ *}}Crate
# CHECK-NOT: {{^ *}}{{Int|Rock|Stone|Cage|Side|many}}
# CHECK: {{^ *}}Puppy
# CHECK-NOT: {{^ *}}{{Int|Rock|Stone|Cage|Side|many}}
using B = Lap<Dog>
#             ^ completion
# CHECK: completion
# CHECK-NOT: {{^ *}}{{Int|Rock|Stone|Cage|Side|many}}
# CHECK: {{^ *}}Dog
# CHECK-NOT: {{^ *}}{{Int|Rock|Stone|Cage|Side|many}}
# CHECK: {{^ *}}Wolf
# CHECK-NOT: {{^ *}}{{Int|Rock|Stone|Cage|Side|many}}
# CHECK: {{^ *}}Puppy
# CHECK-NOT: {{^ *}}{{Int|Rock|Stone|Cage|Side|many}}
using C = Zoo<3, Dog, Crate<Dog>>
#             ^ completion
# CHECK: completion
# CHECK-NOT: {{^ *}}{{Int|Dog|Rock}}
# CHECK: {{^ *}}many
#                     ^ completion
# CHECK: completion
# CHECK-NOT: {{^ *}}{{Int|Rock|many}}
# CHECK: {{^ *}}Dog
# CHECK-NOT: {{^ *}}{{Int|Rock|many}}
#                           ^ completion
# a Crate takes any type
# CHECK: completion
# CHECK: {{^ *}}Int
# CHECK: {{^ *}}Rock
using D = Truck<Crate<Int>>
#               ^ completion
# CHECK: completion
# CHECK-NEXT: Crate
using E = Sided<left, true>
#               ^ completion
# CHECK: completion
# CHECK-NEXT: left Side
# CHECK-NEXT: right Side
# CHECK-NEXT: Side
#                     ^ completion
# CHECK-NEXT: completion
# CHECK-NEXT: true Bool
# CHECK-NEXT: false Bool

fun main() -> Int:
    return 0

#--- unfinished.rl
import ui.scene

cls Board:
    Int a
    fun size() -> Int:
        return self.a

fun twice(Int a) -> Int:
    return a * 2

using Tag = Label<Text{}>

using A = Computed<
#                  ^ completion
# CHECK: completion
# CHECK-NOT: {{^ *}}{{Board |Int |Label}}
# CHECK: {{^ *}}Board::size
# CHECK: {{^ *}}twice
# CHECK-NOT: {{^ *}}{{Board |Int |Label}}
using B = Boxed<Area{padding: 15}, 
#                                  ^ completion
# CHECK: completion
# CHECK-NOT: {{^ *}}{{Int|Vector|Area|Board|twice|MAX_NUMBERS}}
# CHECK-DAG: {{^ *}}Label
# CHECK-DAG: {{^ *}}Column
# CHECK-DAG: {{^ *}}Boxed
# CHECK-DAG: {{^ *}}Tag

#--- later.rl
trait<T> Loud:
    fun noise(T self) -> Int

trait<T> Tame:
    fun pet(T self)

cls<Loud T> Cage:
    T animal

cls<Tame T> Lap:
    T animal

cls Cat:
    Int age

cls Cow:
    Int age

cls Wolf:
    Int age
    fun noise() -> Int:
        return 1

cls Rock:
    Int age

# The parser stops here, so it does not read the functions below.
using A = Cage<
#              ^ completion
# CHECK: completion
# CHECK-NEXT: Cat
# CHECK-NEXT: Cow
# CHECK-NEXT: Wolf
# CHECK-NEXT: completion
using B = Lap<
#             ^ completion
# CHECK: {{^ *}}Int
# CHECK: {{^ *}}Rock

fun noise(Cat cat) -> Int:
    return 1

fun noise(Cow cow) -> Int:
    # noise(Rock rock)
    return 2

fun<T> pet(T any):
    return
