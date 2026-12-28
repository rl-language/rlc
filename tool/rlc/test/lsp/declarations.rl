# RUN: rlc-lsp --annotated %s -i %stdlib | FileCheck %s

# Functions, constraints, and what is not in a type.

cls Circle:
    Int radius

enum Language:
    python
    ruby

cls<Function F> Callback:
    Bool unused

# the trait and the class before the parameters
trait<Language L, T> Emittable:
    #   ^ definition
    # CHECK: diagnostics
    # CHECK-NEXT: definition
    # CHECK-NEXT: `enum Language:`
    fun emit(T shape) -> Int

cls<Exactly<Circle> K> Named:
    #       ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `cls Circle:`
    K kind

map shape_of -> Exactly<Circle>:
    #                   ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `cls Circle:`
    for<T> T -> Circle

fun pick(Int i):
    return

using Select = Callback<pick>
#                       ^ definition
# CHECK-NEXT: definition
# CHECK-NEXT: `fun pick(Int i):`

map interaction:
    Int -> Callback<pick>
    #               ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `fun pick(Int i):`

fun area(Circle c) -> Int:
    #    ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `cls Circle:`
    let copy = c
    #   ^ hover
    # CHECK-NEXT: hover
    # CHECK-NEXT: copy: Circle
    #   ^ references
    # CHECK-NEXT: references
    return copy.radius
    #           ^ completion
    # CHECK: completion
    # CHECK-NEXT: radius Int

fun main() -> Int:
    let c : Circle
    return area(c)
    #      ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `fun area(Circle c) -> Int:`
    #      ^ documentSymbol
    # CHECK-NEXT: documentSymbol
    # CHECK-NEXT: none
    #      ^ unknown
    # CHECK-NEXT: unknown
    # CHECK-NEXT: method not found: textDocument/unknown
