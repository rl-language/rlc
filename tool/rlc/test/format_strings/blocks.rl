# RUN: rlc %s -o %t -i %stdlib && %t%exeext | FileCheck %s
# RUN: rlc --interpret %s -i %stdlib | FileCheck %s
# RUN: rlc %s --format -i %stdlib > %t.rl
# RUN: rlc %t.rl --format -i %stdlib | diff %t.rl -

import string
import serialization.print

fun field(String name) -> String:
    return """
        @name@ = None
        @if name == "id":
        # primary key
        @end
        """

fun klass(String name, Vector<String> fields) -> String:
    return """
        class @name@:
            @for f in fields:
            @field(f)@
            @end
            @if fields.size() == 0:
                pass
            @else if fields.size() == 1:
                # one field
            @else:
                # @fields.size()@ fields
            @end
        """

fun main() -> Int:
    let fields : Vector<String>
    fields.append("id"s)
    fields.append("y"s)

    # a nested result is inserted lined up with where it starts, and never
    # ends with a newline, even when its last line is @end
    # CHECK: {{^}}class Point:{{$}}
    # CHECK-NEXT: {{^}}    id = None{{$}}
    # CHECK-NEXT: {{^}}    # primary key{{$}}
    # CHECK-NEXT: {{^}}    y = None{{$}}
    # CHECK-NEXT: {{^}}    # 2 fields{{$}}
    # CHECK-NEXT: {{^}}--{{$}}
    print(klass("Point"s, fields) + "\n--"s)

    let empty : Vector<String>
    # CHECK-NEXT: {{^}}class Empty:{{$}}
    # CHECK-NEXT: {{^}}    pass{{$}}
    # CHECK-NEXT: {{^}}--{{$}}
    print(klass("Empty"s, empty) + "\n--"s)

    # values inserted in the middle of a line line up with their first line
    # CHECK-NEXT: {{^}}x = id = None{{$}}
    # CHECK-NEXT: {{^}}    # primary key{{$}}
    print("""
        x = @field("id"s)@
        """)

    # tabs before the value are kept in the indentation
    # CHECK-NEXT: {{^}}a:	id = None{{$}}
    # CHECK-NEXT: {{^}}  	# primary key{{$}}
    print("""
        a:	@field("id"s)@
        """)

    # the body of a block loses its extra indentation, blank lines inside a
    # block belong to it
    # CHECK-NEXT: {{^}}items:{{$}}
    # CHECK-NEXT: {{^}}- id{{$}}
    # CHECK-EMPTY:
    # CHECK-NEXT: {{^}}- y{{$}}
    # CHECK-EMPTY:
    # CHECK-NEXT: {{^}}done{{$}}
    print("""
        items:
        @for f in fields:
            - @f@

        @end
        done
        """)

    # blocks nest, and loop variables are visible in inner blocks
    # CHECK-NEXT: {{^}}id: first{{$}}
    # CHECK-NEXT: {{^}}y: other{{$}}
    print("""
        @for f in fields:
            @if f == "id":
                @f@: first
            @else:
                @f@: other
            @end
        @end
        """)

    # every line of a block ends with a newline, the string drops the last one
    # CHECK-NEXT: {{^}}[id,{{$}}
    # CHECK-NEXT: {{^}}y,]{{$}}
    print("["s + """
        @for f in fields:
        @f@,
        @end
        """.add("]"s))

    # join puts a separator between the elements
    # CHECK-NEXT: {{^}}f(id, y){{$}}
    print("""
        f(@join(fields, ", ")@)
        """)
    return 0
