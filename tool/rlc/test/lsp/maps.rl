# RUN: rlc-lsp --annotated %s -i %stdlib | FileCheck %s

cls Circle:
    Int radius

cls<T> Handler:
    T value

trait<T> Shape:
    fun area(T shape) -> Int

# CHECK: diagnostics
map kinds:
#   ^ hover
#   ^ references
    # CHECK-NEXT: hover
    # CHECK-NEXT: map kinds{{$}}
    # CHECK-NEXT: references
    # CHECK-NEXT: `kinds`
    # CHECK-NEXT: `kinds`
    # CHECK-NEXT: `kinds`
    Int -> Int
    Circle, Bool -> Handler<GameMark>
    # ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `cls Circle:`
    #               ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `cls<T> Handler:`
    #                       ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `act mark(Int x)`
    for<Shape T> Handler<T> -> T
    #   ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `trait<T> Shape:`
    Handler<Circle> -> Float
    #       ^ hover
    # CHECK-NEXT: hover
    # CHECK-NEXT: cls Circle

@classes
act play() -> Game:
    act mark(Int x)

fun choose(type T) -> type:
    # a call in a compile time function has no result yet
    return kinds(T)
    #      ^ hover
    # CHECK-NEXT: hover
    # CHECK-NEXT: map kinds{{$}}

fun main() -> Int:
    let x : kinds(Circle)
    #       ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `map kinds:`
    #       ^ hover
    # CHECK-NEXT: hover
    # CHECK-NEXT: map kinds, here Handler<GameMark>
    #             ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `cls Circle:`
    #   ^ hover
    # CHECK-NEXT: hover
    # CHECK-NEXT: x: Handler<GameMark> (written as kinds(Circle))
    # a map is completed once, and not once for each rule
    let y : kinds(Int)
    #       ^ completion
    # CHECK-NEXT: completion
    # CHECK: kinds (type) -> type
    # CHECK-NOT: kinds
    # CHECK: choose (type) -> type
    let z : choose(Int)
    #       ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `fun choose(type T) -> type:`
    return 0
