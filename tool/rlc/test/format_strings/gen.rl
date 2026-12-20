# RUN: rlc %s -o %t -i %stdlib && %t%exeext | FileCheck %s
# RUN: rlc --interpret %s -i %stdlib | FileCheck %s
# RUN: rlc %s --format -i %stdlib > %t.rl
# RUN: rlc %t.rl --format -i %stdlib | diff %t.rl -
# RUN: FileCheck %s --check-prefix=FORMAT --input-file %t.rl

import string
import serialization.print

cls Point:
    Int x
    Int y

    # FORMAT: {{^}}  gen describe():{{$}}
    # FORMAT-NEXT: {{^}}    """{{$}}
    # FORMAT-NEXT: {{^}}    Point(@self.x@, @self.y@){{$}}
    # FORMAT-NEXT: {{^}}    """{{$}}
    gen describe():
        """
        Point(@self.x@, @self.y@)
        """

# FORMAT: {{^}}gen<T> listing(Vector<T> items, String title):{{$}}
gen<T> listing(Vector<T> items, String title):
    """
    @title@:
    @for item in items:
    - @item@
    @end
    """

# generators are selected by overload resolution like other functions
gen describe(Int value):
    """
    the number @value@
    """

gen describe(Bool value):
    """
    @if value:
    yes
    @else:
    no
    @end
    """

fun main() -> Int:
    let p : Point
    p.x = 3
    # CHECK: Point(3, 0)
    print(p.describe())

    let names : Vector<String>
    names.append("a"s)
    names.append("b"s)
    # CHECK-NEXT: names:
    # CHECK-NEXT: - a
    # CHECK-NEXT: - b
    print(listing(names, "names"s))

    # CHECK-NEXT: the number 4
    print(describe(4))
    # CHECK-NEXT: no
    print(describe(false))
    return 0
