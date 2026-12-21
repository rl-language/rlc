# Values of the scene as Python source.

import ui.values

fun py_string(StringLiteral text) -> String:
    return quoted(text)

fun py_string(String text) -> String:
    return quoted(text)

# a color as Python: a name, an (r, g, b) tuple or None for the theme
fun py_color(Color color) -> String:
    if color is Rgb:
        return "("s + to_string(color.r) + ", "s + to_string(color.g) + ", "s + to_string(color.b) + ")"s
    if color is Palette:
        if as_int(color) != 0:
            return py_string(palette_name(color))
    return "None"s

# the faces of a cell as a Python list of (text, color) pairs, on one line
fun<Int Count> py_faces(Face[Count] faces) -> String:
    let out = "["s
    let i = 0
    while i < Count:
        if i != 0:
            out.append(", ")
        out.append("("s + py_string(faces[i].text) + ", "s + py_color(faces[i].color) + ")"s)
        i = i + 1
    out.append("]")
    return out

fun py_faces(Vector<Face> faces) -> String:
    let out = "["s
    let i = 0
    while i < faces.size():
        if i != 0:
            out.append(", ")
        out.append("("s + py_string(faces.get(i).text) + ", "s + py_color(faces.get(i).color) + ")"s)
        i = i + 1
    out.append("]")
    return out

# a list of Python strings
fun py_strings(Vector<String> texts) -> String:
    let out = "["s
    let i = 0
    while i < texts.size():
        if i != 0:
            out.append(", ")
        out.append(py_string(texts.get(i)))
        i = i + 1
    out.append("]")
    return out
