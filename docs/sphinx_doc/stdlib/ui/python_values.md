# python_values.rl

## Free Functions

- **Function**: `py_string(StringLiteral text) -> String`
- **Function**: `py_string(String text) -> String`
- **Function**: `py_color(Color color) -> String`

```text
 a color as Python: a name, an (r, g, b) tuple or None for the theme
```

- **Function**: `py_faces<Count : Int>(Face[Count] faces) -> String`

```text
 the faces of a cell as a Python list of (text, color) pairs, on one line
```

- **Function**: `py_faces(Vector<Face> faces) -> String`
- **Function**: `py_strings(Vector<String> texts) -> String`

```text
 a list of Python strings
```
