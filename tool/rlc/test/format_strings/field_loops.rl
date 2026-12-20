# RUN: rlc %s -o %t -i %stdlib --sanitize && %t%exeext | FileCheck %s
# RUN: rlc --interpret %s -i %stdlib | FileCheck %s
# RUN: rlc %s --format -i %stdlib > %t.rl
# RUN: rlc %t.rl --format -i %stdlib | diff %t.rl -

import string
import serialization.print

cls Point:
    Int x
    Int y

cls Shape:
    Point origin
    Bool visible
    String name

# the field name and its value
gen describe(Point p):
    """
    @for name, value of p:
    @name@ = @value@
    @end
    """

# a template, where each field has its own type
gen<T> python_dict(T value):
    """
    {
        @for name, field of value:
        "@name@": @field@,
        @end
    }
    """

# several values iterated together, without the field name
gen differences(Point a, Point b):
    """
    @for left, right of a, b:
    @left@ -> @right@
    @end
    """

# directives in the body, choosing by the type of each field
gen<T> nested(T value):
    """
    @for name, field of value:
    @if field is Point:
    @name@:
        @describe(field)@
    @else:
    @name@: @field@
    @end
    @end
    """

fun main() -> Int:
    let p : Point
    p.x = 3
    p.y = 4
    # CHECK: x = 3
    # CHECK-NEXT: y = 4
    print(describe(p))

    # CHECK-NEXT: {
    # CHECK-NEXT:     "x": 3,
    # CHECK-NEXT:     "y": 4,
    # CHECK-NEXT: }
    print(python_dict(p))

    let q : Point
    q.x = 5
    # CHECK-NEXT: 3 -> 5
    # CHECK-NEXT: 4 -> 0
    print(differences(p, q))

    let shape : Shape
    shape.origin = p
    shape.name = "box"s
    # CHECK-NEXT: origin:
    # CHECK-NEXT:     x = 3
    # CHECK-NEXT:     y = 4
    # CHECK-NEXT: visible: false
    # CHECK-NEXT: name: box
    print(nested(shape))
    return 0
