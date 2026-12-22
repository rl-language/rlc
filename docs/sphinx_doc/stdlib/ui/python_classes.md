# python_classes.rl

## Class Python

### Fields
- `Bool unused`

## Free Functions

- **Function**: `python_classes<T>(T game) -> String`
- **Function**: `root_value(Python language) -> String`

```text
 ---- reading the game
```

- **Function**: `index_value(Python language, Int position) -> String`
- **Function**: `array_element(Python language, String array, String index) -> String`
- **Function**: `vector_element(Python language, String vector, String index) -> String`
- **Function**: `read_number(Python language, String value) -> String`
- **Function**: `class_text(Python language, String name, String base, String doc, String body) -> String`

```text
 ---- the module
```

- **Function**: `class_separator(Python language) -> String`
- **Function**: `module_text(Python language, String declared, Child root) -> String`
- **Function**: `label_body(Python language, StringLiteral prefix, StringLiteral method, StringLiteral suffix) -> String`

```text
 ---- leaves
```

- **Function**: `cell_body(Python language, Vector<Face> faces, Int first) -> String`
- **Function**: `button_body(Python language, String title) -> String`
- **Function**: `ring_body(Python language, Circle circle) -> String`
- **Function**: `picture_body(Python language, StringLiteral file, Int width, Int height, Vector<String> names) -> String`
- **Function**: `enum_body(Python language, Vector<String> names) -> String`
- **Function**: `py_child(Child child) -> String`

```text
 ---- containers
```

- **Function**: `container_body(Python language, Vector<Child> children) -> String`
- **Function**: `titled_body(Python language, String title, Child child) -> String`
- **Function**: `py_size(StringLiteral name, Size given, String text)`
- **Function**: `py_style(Sizes sizes) -> String`
- **Function**: `styled_body(Python language, Sizes sizes, Vector<Child> children) -> String`
- **Function**: `grid_body(Python language, Int columns, Int count, Child item) -> String`
- **Function**: `list_body(Python language, Child item) -> String`
- **Function**: `scatter_body(Python language, String x, String y, Child item) -> String`
- **Function**: `asking_body(Python language, StringLiteral function, Bool whole_game, Vector<Child> children) -> String`
- **Function**: `placed_body(Python language, StringLiteral x, StringLiteral y, Child item) -> String`
- **Function**: `choice_value(Python language, Int position) -> String`

```text
 ---- the targets and the buttons of an action
```

- **Function**: `py_ranges(Vector<Int> lows, Vector<Int> highs) -> String`
- **Function**: `spots_body(Python language, Vector<Int> lows, Vector<Int> highs, Child item) -> String`
- **Function**: `spot_body(Python language, String x, String y, Child content) -> String`
- **Function**: `face_body(Python language, Child content, StringLiteral action, String field, ArgumentBounds bounds, Int value) -> String`
- **Function**: `py_buttons(Vector<Int> buttons) -> String`

```text
 ---- clicks
```

- **Function**: `py_arguments(Vector<String> arguments, Vector<Bool> optional) -> String`

```text
 the arguments of a call, where those that read a selection are in the
 variables arg0, arg1 and so on
```

- **Function**: `click_body(Python language, ResolvedClick click, Vector<String> arguments, Vector<Bool> optional) -> String`

```text
 A Select click selects its argument. A click on a function of the game
 calls it, after its precondition. A click on an action builds the
 action, which the runtime applies when it is legal. Each is not legal
 while an argument that reads a selection has nothing selected.
```

- **Function**: `selection_method(Python language, String name, String value) -> String`
- **Function**: `selection_value(Python language, String name) -> String`
- **Function**: `function_call(Python language, String name, Vector<String> arguments) -> String`
- **Function**: `clicks_body(Python language, Vector<Int> buttons, Vector<String> clicks) -> String`
