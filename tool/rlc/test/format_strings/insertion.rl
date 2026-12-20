# RUN: rlc %s -o %t -i %stdlib && %t%exeext | FileCheck %s
# RUN: rlc --interpret %s -i %stdlib | FileCheck %s
# RUN: rlc %s --format -i %stdlib > %t.rl
# RUN: rlc %t.rl --format -i %stdlib | diff %t.rl -
# RUN: FileCheck %s --check-prefix=FORMAT --input-file %t.rl

import string
import serialization.print

cls Money:
    Int cents

# a type chooses its own text with Formattable
fun append_formatted(Money money, String output):
    append_to_string(money.cents / 100, output)
    output.append(" euro")

fun greet(String name, Int count, Bool urgent) -> String:
    return """
        hello @name@, you have @count@ messages, urgent: @urgent@
        """

fun main() -> Int:
    # CHECK: hello world, you have 3 messages, urgent: true
    print(greet("world"s, 3, true))

    # strings are inserted without quotes, to_string quotes them. @" is a
    # quote, so a literal inserted first needs a space after the leader
    let name = "x"s
    # CHECK-NEXT: x "x" lit
    print("""
        @name@ @to_string(name)@ @ "lit"@
        """)

    # any expression can be inserted, literal text follows it directly
    # CHECK-NEXT: def area(self): return 12
    let method = "area"s
    print("""
        def @method@(self): return @3 * 4@
        """)

    # the leader written twice and before a quote is literal
    # CHECK-NEXT: mail@@host @ "quoted"
    print("""
        mail@@@@host @@ @"quoted@"
        """)

    # a line holding only three quotes ends the string, so @" gives them
    # CHECK-NEXT: """docstring"""
    print("""
        @"""docstring@"""
        """)

    # another leader, for text that uses @
    # FORMAT: {{^}}  print("""${{$}}
    # CHECK-NEXT: @decorator x
    print("""$
        @decorator $name$
        """)

    # the text is raw: backslashes are kept
    # CHECK-NEXT: print("a\nb")
    print("""
        print("a\nb")
        """)

    # the margin is the column of the closing quotes, the rest is kept
    # CHECK-NEXT: {{^}}top{{$}}
    # CHECK-NEXT: {{^}}  indented{{$}}
    # CHECK-EMPTY:
    # CHECK-NEXT: {{^}}after a blank line{{$}}
    print("""
        top
          indented

        after a blank line
        """)

    # Formattable
    let money : Money
    money.cents = 250
    # CHECK-NEXT: price: 2 euro
    print("""
        price: @money@
        """)

    # every line ends with a newline and the last one is dropped, so a string
    # of one blank line is empty and one of two blank lines is a newline
    # CHECK-NEXT: {{^}}[]{{$}}
    print("["s + """
        """ + "]"s)
    # CHECK-NEXT: {{^}}[]{{$}}
    print("["s + """

        """ + "]"s)
    # CHECK-NEXT: {{^}}[{{$}}
    # CHECK-NEXT: {{^}}]{{$}}
    print("["s + """


        """ + "]"s)
    return 0
