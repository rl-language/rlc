# Values of the scene that every backend writes in its own language: the
# text of strings, the names of colors and enums, the first face of a cell.

import string
import bounded_arg
import collections.vector
import ui.scene

# text between double quotes, with quotes, backslashes and newlines escaped
# as both Python and JavaScript read them
fun quoted(String text) -> String:
    let out = "\""s
    let i = 0
    while i < text.size():
        let c = text.get(i)
        if c == '"' or c == '\\':
            out.append('\\')
        if c == '\n':
            out.append("\\n")
        else:
            out.append(c)
        i = i + 1
    out.append('"')
    return out

fun quoted(StringLiteral text) -> String:
    return quoted(s(text))

# the names of Palette, as pygame and the canvas know them
fun palette_name(Palette color) -> StringLiteral:
    let names = ["none", "red", "green", "blue", "yellow", "orange", "purple", "black", "white", "gray"]
    return names[as_int(color)]

# the smallest value of a type a cell shows, which shows its first face
trait<T> Bounded:
    fun lowest(T value) -> Int

fun<Int min, Int max> lowest(BInt<min, max> value) -> Int:
    return min

fun<T> first_face(T value) -> Int:
    if value is Bounded:
        return lowest(value)
    return 0

# the functions the compiler declares for each enum
trait<T> EnumMembers:
    fun max(T value) -> Int
    fun from_int(T value, Int index)
    fun as_string_literal(T value) -> StringLiteral

# the names of the members of the enum V, in order
fun<V> enum_names(V value) -> Vector<String>:
    let names : Vector<String>
    let member : V
    if member is EnumMembers:
        let i = 0
        while i <= max(member):
            from_int(member, i)
            names.append(s(as_string_literal(member)))
            i = i + 1
    return names
