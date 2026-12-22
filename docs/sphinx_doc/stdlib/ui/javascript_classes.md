# javascript_classes.rl

## Class JavaScript

### Fields
- `Bool unused`

## Free Functions

- **Function**: `javascript_classes<T>(T game) -> String`
- **Function**: `js_string(String text) -> String`

```text
 ---- values
```

- **Function**: `js_string(StringLiteral text) -> String`
- **Function**: `js_color(Color color) -> String`

```text
 a color as CSS, or null for the theme
```

- **Function**: `js_faces(Vector<Face> faces) -> String`
- **Function**: `js_strings(Vector<String> texts) -> String`
- **Function**: `js_numbers(Vector<Int> numbers) -> String`
- **Function**: `js_child(Child child) -> String`
- **Function**: `root_value(JavaScript language) -> String`

```text
 ---- reading the game
```

- **Function**: `index_value(JavaScript language, Int position) -> String`
- **Function**: `array_element(JavaScript language, String array, String index) -> String`
- **Function**: `vector_element(JavaScript language, String vector, String index) -> String`
- **Function**: `read_number(JavaScript language, String value) -> String`
- **Function**: `class_text(JavaScript language, String name, String base, String doc, String body) -> String`

```text
 ---- the module
```

- **Function**: `class_separator(JavaScript language) -> String`
- **Function**: `module_text(JavaScript language, String declared, Child root) -> String`
- **Function**: `label_body(JavaScript language, StringLiteral prefix, StringLiteral method, StringLiteral suffix) -> String`

```text
 ---- leaves
```

- **Function**: `cell_body(JavaScript language, Vector<Face> faces, Int first) -> String`
- **Function**: `button_body(JavaScript language, String title) -> String`
- **Function**: `ring_body(JavaScript language, Circle circle) -> String`
- **Function**: `picture_body(JavaScript language, StringLiteral file, Int width, Int height, Vector<String> names) -> String`
- **Function**: `enum_body(JavaScript language, Vector<String> names) -> String`
- **Function**: `container_body(JavaScript language, Vector<Child> children) -> String`

```text
 ---- containers
```

- **Function**: `titled_body(JavaScript language, String title, Child child) -> String`
- **Function**: `js_size(StringLiteral name, Size given, String text)`
- **Function**: `js_style(Sizes sizes) -> String`
- **Function**: `styled_body(JavaScript language, Sizes sizes, Vector<Child> children) -> String`
- **Function**: `grid_body(JavaScript language, Int columns, Int count, Child item) -> String`
- **Function**: `list_body(JavaScript language, Child item) -> String`
- **Function**: `scatter_body(JavaScript language, String x, String y, Child item) -> String`
- **Function**: `asking_body(JavaScript language, StringLiteral function, Bool whole_game, Vector<Child> children) -> String`
- **Function**: `placed_body(JavaScript language, StringLiteral x, StringLiteral y, Child item) -> String`
- **Function**: `choice_value(JavaScript language, Int position) -> String`

```text
 ---- the targets and the buttons of an action
```

- **Function**: `js_ranges(Vector<Int> lows, Vector<Int> highs) -> String`

```text
 the [low, high] pairs of the values, with high excluded
```

- **Function**: `spots_body(JavaScript language, Vector<Int> lows, Vector<Int> highs, Child item) -> String`
- **Function**: `spot_body(JavaScript language, String x, String y, Child content) -> String`
- **Function**: `face_body(JavaScript language, Child content, StringLiteral action, String field, ArgumentBounds bounds, Int value) -> String`
- **Function**: `js_arguments(Vector<String> arguments, Vector<Bool> optional) -> String`

```text
 ---- clicks
 the arguments of a call, where those that read a selection are in the
 variables arg0, arg1 and so on
```

- **Function**: `click_body(JavaScript language, ResolvedClick click, Vector<String> arguments, Vector<Bool> optional) -> String`

```text
 A Select click selects its argument. A click on a function of the game
 calls it, after its precondition. A click on an action builds the
 action, which the runtime applies when it is legal. Each is not legal
 while an argument that reads a selection has nothing selected.
```

- **Function**: `selection_method(JavaScript language, String name, String value) -> String`
- **Function**: `selection_value(JavaScript language, String name) -> String`
- **Function**: `function_call(JavaScript language, String name, Vector<String> arguments) -> String`
- **Function**: `clicks_body(JavaScript language, Vector<Int> buttons, Vector<String> clicks) -> String`
