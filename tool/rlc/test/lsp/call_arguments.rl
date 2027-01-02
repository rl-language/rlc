# RUN: split-file %s %t
# RUN: rlc %t/valid.rl --type-checked -i %stdlib -o %t/checked
# RUN: rlc-lsp --annotated %t/valid.rl -i %stdlib | FileCheck %t/valid.rl
# RUN: rlc-lsp --annotated %t/unfinished.rl -i %stdlib | FileCheck %t/unfinished.rl

# The template arguments written in a call are completed with what the
# parameters of the function accept, and are mentions of what they name.

#--- valid.rl
enum Side:
    left
    right

trait<T> Loud:
    fun noise(T self) -> Int

cls Dog:
    Int age

cls Rock:
    Int weight

fun noise(Dog dog) -> Int:
    return 1

fun<T> make() -> T:
    let result : T
    return result

fun<Loud T, Int N> record() -> Int:
    let animal : T
    return noise(animal) * N

fun<Side S> turn() -> Int:
    return S.value

fun<Function F> apply(Int a) -> Int:
    return a

fun twice(Int a) -> Int:
    return a * 2

const many = 5

cls<K> Crate:
    K content

    fun<Loud T> swap() -> T:
        let other : T
        return other

fun main() -> Int:
    let crate : Crate<Rock>
    let total = record<Dog, 3>()
    #                  ^ completion
    # CHECK: completion
    # CHECK-NEXT: {{^ *}}Dog
    #                       ^ completion
    # CHECK-NEXT: completion
    # CHECK-NEXT: {{^ *}}many
    #                  ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: 8:1 `cls Dog:`
    #                  ^ hover
    # CHECK-NEXT: hover
    # CHECK: cls Dog
    #                  ^ references
    # CHECK: references
    # CHECK-NEXT: 14:11 `Dog`
    # CHECK-NEXT: 45:24 `Dog`
    # CHECK-NEXT: 75:28 `Dog`
    total = total + turn<left>()
    #                    ^ completion
    # CHECK: completion
    # CHECK-NEXT: left Side
    # CHECK-NEXT: right Side
    # CHECK-NEXT: Side
    total = total + apply<twice>(3)
    #                     ^ completion
    # CHECK-NEXT: completion
    # CHECK-NOT: {{^ *}}{{Rock|Dog|many}}
    # CHECK: {{^ *}}twice
    # CHECK-NOT: {{^ *}}{{Rock|Dog|many}}
    let other = crate.swap<Dog>()
    #                      ^ completion
    # CHECK: completion
    # CHECK-NEXT: {{^ *}}Dog
    # any type fits
    let more = make<Rock>()
    #               ^ completion
    # CHECK-NEXT: completion
    # CHECK-NOT: {{^ *}}{{crate|twice}}
    # CHECK-DAG: {{^ *}}Int
    # CHECK-DAG: {{^ *}}Rock
    # CHECK-NOT: {{^ *}}{{crate|twice}}
    #               ^ rename newName=Stone
    # CHECK: rename newName=Stone
    # CHECK-NEXT: 11:5 `Rock` -> `Stone`
    # CHECK-NEXT: 44:23 `Rock` -> `Stone`
    # CHECK-NEXT: 80:21 `Rock` -> `Stone`
    return total

#--- unfinished.rl
trait<T> Loud:
    fun noise(T self) -> Int

cls Dog:
    Int age

cls Rock:
    Int weight

fun noise(Dog dog) -> Int:
    return 1

fun<T, Loud A> record(T first) -> Int:
    return 1

fun main() -> Int:
    let a = record<Int, 
    #                   ^ completion
    # CHECK: completion
    # CHECK-NEXT: {{^ *}}Dog
    # CHECK-NOT: {{Int|Rock}}
