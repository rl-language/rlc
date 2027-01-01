# ui.emitter

The source of an interface while it is written: a class for each distinct
widget, in Python for pygame or in JavaScript for a browser.

A widget (see `ui.emittable`) writes the fields and the methods of its class
with the functions here. They write the syntax of the language, so most
widgets are the same for both:

**Example:**

```rl
let made = widget_class("Ring"s, "ring"s)
add_field(out, made, "radius", to_string(C.radius))
```

Change the generated radius from 10 to 20 pixels.

| Before | After |
| --- | --- |
| ![emitter before](../../imgs/ui/reference/emitter_before.png) | ![emitter after](../../imgs/ui/reference/emitter_after.png) |

This is `radius = 20` in Python and `static radius = 20;` in JavaScript.

```rlc
import ui.emitter
```

It also imports [`string`](../string.md), [`collections.vector`](../collections/vector.md), [`diagnostics`](../diagnostics.md), [`export`](../export.md), [`enum_utils`](../enum_utils.md), [`ui.theme`](../ui/theme.md), [`ui.values`](../ui/values.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/emitter.rl)

## Language

```rlc
enum Language:
    python
    javascript
```

The languages in which an interface can be written.

**Satisfies:** [`BoundedInBytes`](../serialization/to_byte_vector.md#boundedinbytes), [`ByteVectorParsable`](../serialization/to_byte_vector.md#bytevectorparsable), [`ByteVectorSerializable`](../serialization/to_byte_vector.md#bytevectorserializable), [`Enum`](../enum_utils.md#enum), [`Enumerable`](../enumeration.md#enumerable), [`StringParsable`](../string.md#stringparsable), [`StringSerializable`](../string.md#stringserializable).

## Child

```rlc
cls Child:
    String attribute
    String name
    String access
```

A widget inside of another: the attribute that holds it, its class, and the
fields that lead from the value of its parent to its own, as
`turn_count.value`, or nothing for the same value.

## Emitted

```rlc
cls Emitted:
    Child child
    Bool pending
    String base
    String body
    # a text that names the class better than its path, as "End move"
    String caption
```

The class of a widget. While it is `pending` it is still to be declared, with
`base` and `body`.

## ValueCode

```rlc
cls ValueCode:
    # the text, as `self.indices[0]`
    String code
    # The number can be missing, as `Selected` while nothing is selected. A click
    # does nothing then.
    Bool optional
    # it is an `OwnValue`: each button has its own number
    Bool own
```

How the interface computes a number, as `value_code` returns it.

## ResolvedClick

```rlc
cls ResolvedClick:
    StringLiteral location
    Int button
    # the action, or the function that returns it, or the selection
    StringLiteral name
    Bool member
    Bool returned
    Bool select
    Vector<ValueCode> arguments
    # The numbers that the action receives, in order: the values that each can
    # have, its path from the action, as position.x, and a name for it that can
    # be a variable.
    Vector<ValueRange> ranges
    Vector<Bool> booleans
    Vector<String> paths
    Vector<String> fields
    # another click with the same button comes first, and this one is made
    # only when that one is not legal, as FirstLegal says
    Bool alternative
```

A click on a widget, checked: the button of the mouse, where 0 is the mouse
over the widget, and what it does.

## SceneTarget

```rlc
cls SceneTarget:
    StringLiteral widget
    Vector<ResolvedClick> clicks
```

A widget that takes clicks, with the code of what they do.

## EventMatch

```rlc
cls EventMatch:
    StringLiteral location
    StringLiteral simulation
    Bool found
    StringLiteral first
```

A rule of `simulation_events` that looks for its widget.

## Emitter

```rlc
cls<G, Language L> Emitter:
    # the declared classes, children first
    String module
    Vector<String> keys
    Vector<String> names
    # what each name was made from, to number the next one
    Vector<String> suggestions
    # the element of each enclosing collection, as the language reads it, and
    # its fields that are numbers, which Get reads. The first is empty when a click
    # cannot read the element again
    Vector<String> elements
    Vector<Vector<String>> element_fields
    # whether the functions of the next Placed take the indices of those too
    Bool every_index
    Vector<EventMatch> matches
    # the rules that errors point at
    StringLiteral scene_location
    StringLiteral event_location
    Vector<SceneTarget> targets
    # whether the widget is shown beside the mouse, where nothing clicks it
    Bool beside
    # whether only the errors are wanted, and not the classes
    Bool only_checks
    Bool editor
```

The interface of the game G, in the language L.

### Functions on Emitter

```rlc
fun<G, Language L> is_python(Emitter<G, L> out) -> Bool
```

Whether the interface is written in Python.

```rlc
fun<G, Language L> either(
    Emitter<G, L> out,
    StringLiteral python,
    StringLiteral javascript
) -> String
```

Returns `python` or `javascript`, whichever the interface is written in.

```rlc
fun<G, Language L> record_target(
    Emitter<G, L> out,
    StringLiteral widget,
    Vector<ResolvedClick> clicks
)
```

Lists a widget among those that take clicks.

```rlc
fun<G, Language L> quoted(Emitter<G, L> out, String text) -> String
fun<G, Language L> quoted(Emitter<G, L> out, StringLiteral text) -> String
```

A text between double quotes, as both languages read it.

```rlc
fun<G, Language L> comma_separated(Emitter<G, L> out, Vector<String> parts) -> String
```

Joins texts with commas.

```rlc
fun<G, Language L> list_code(Emitter<G, L> out, Vector<String> parts) -> String
```

```rlc
fun<G, Language L> texts_code(Emitter<G, L> out, Vector<String> texts) -> String
```

A list of texts, as `["a", "b"]`.

```rlc
fun<G, Language L> bool_code(Emitter<G, L> out, Bool value) -> String
```

```rlc
fun<G, Language L> tuple_code(Emitter<G, L> out, Vector<String> parts) -> String
```

A few values together: `(a, b)` in Python and `[a, b]` in JavaScript.

```rlc
fun<G, Language L> pair_code(Emitter<G, L> out, String first, String second) -> String
```

```rlc
fun<G, Language L> color_code(Emitter<G, L> out, Color color) -> String
```

A color: its name, its numbers, or nothing for that of the theme.

```rlc
fun<G, Language L> add_entry(
    Emitter<G, L> out,
    Vector<String> entries,
    StringLiteral name,
    String code
)
```

Adds `name` to the entries of a `dictionary_code`.

```rlc
fun<G, Language L> add_color(
    Emitter<G, L> out,
    Vector<String> entries,
    StringLiteral name,
    Color color
)
```

As `add_entry`, for a color that is not that of the theme.

```rlc
fun<G, Language L> dictionary_code(Emitter<G, L> out, Vector<String> entries) -> String
```

```rlc
fun<G, Language L> is_keyword(Emitter<G, L> out, String name) -> Bool
```

Whether `name` is a keyword of the language.

```rlc
fun<G, Language L> member_name(Emitter<G, L> out, String name) -> String
fun<G, Language L> member_name(Emitter<G, L> out, StringLiteral name) -> String
```

The name of a field or of a method in the wrapper. A keyword can be one in
JavaScript, but not what every value of the wrapper has.

```rlc
fun<G, Language L> member_path(Emitter<G, L> out, String path) -> String
```

The `member_name` of each field of a path, as `position.from_` for
`position.from`.

```rlc
fun<G, Language L> class_name(Emitter<G, L> out, StringLiteral name) -> String
```

The name of a class in the wrapper.

```rlc
fun<G, Language L> is_taken_in_methods(Emitter<G, L> out, String name) -> Bool
```

Whether a method that makes an action cannot have a variable with this name,
because it is a keyword or because the method uses the name for something
else.

```rlc
fun<G, Language L> root_code(Emitter<G, L> out) -> String
```

The state of the game.

```rlc
fun<G, Language L> index_code(Emitter<G, L> out, Int position) -> String
```

The position of the element shown, in the collection number `position`
around the widget, starting from the outermost.

```rlc
fun<G, Language L> choice_code(Emitter<G, L> out, Int position) -> String
```

The value of the argument number `position` that a target of ActionSpots
stands for.

```rlc
fun<G, Language L> array_element(
    Emitter<G, L> out,
    String array,
    String index
) -> String
fun<G, Language L> vector_element(
    Emitter<G, L> out,
    String vector,
    String index
) -> String
```

```rlc
fun<G, Language L> called(Emitter<G, L> out, StringLiteral name, Bool member) -> String
```

Free functions are looked up on the module. Methods carry the wrapper
spelling and the original precondition name, and take their receiver first.

```rlc
fun<G, Language L> helper_call(
    Emitter<G, L> out,
    StringLiteral helper,
    String target,
    Vector<String> arguments
) -> String
```

A runtime helper takes a generated function reference or a selection key.

```rlc
fun<G, Language L> call_code(
    Emitter<G, L> out,
    StringLiteral name,
    Bool member,
    Vector<String> arguments
) -> String
```

The number that a function of the game returns, which is missing when the
function cannot be called or an argument is missing.

```rlc
fun<G, Language L> result_code(
    Emitter<G, L> out,
    StringLiteral name,
    Bool member,
    Vector<String> arguments
) -> String
```

What a function of the game returns, when it is not a number.

```rlc
fun<G, Language L> widget_class(
    Emitter<G, L> out,
    StringLiteral base,
    StringLiteral attribute
) -> Emitted
fun<G, Language L> widget_class(
    Emitter<G, L> out,
    StringLiteral base,
    String attribute
) -> Emitted
```

Starts the class of a widget. `base` is a class of the runtimes,
rlc.pygame_ui.base and ui/canvas/base.mjs, and `attribute` is what the class
around it calls the widget.

```rlc
fun<G, Language L> field_text(
    Emitter<G, L> out,
    StringLiteral name,
    String code
) -> String
```

```rlc
fun<G, Language L> add_field(
    Emitter<G, L> out,
    Emitted made,
    StringLiteral name,
    String code
)
```

Adds a field to a class.

```rlc
fun<G, Language L> add_text(Emitter<G, L> out, Emitted made, String text)
```

Adds methods, or other text, to a class, after a blank line.

```rlc
gen<G, Language L> python_method(
    Emitter<G, L> out,
    StringLiteral name,
    String parameters,
    String code
)
gen<G, Language L> javascript_method(
    Emitter<G, L> out,
    StringLiteral name,
    String parameters,
    String code
)
```

```rlc
fun<G, Language L> add_method(
    Emitter<G, L> out,
    Emitted made,
    StringLiteral name,
    StringLiteral parameters,
    String code
)
```

Adds a method that returns `code`.

```rlc
fun<G, Language L> child_code(Emitter<G, L> out, Child child) -> String
fun<G, Language L> named_child_code(Emitter<G, L> out, Child child) -> String
```

```rlc
fun<G, Language L> add_children(Emitter<G, L> out, Emitted made, Vector<Child> children)
```

Adds the field with the widgets inside of a class.

```rlc
gen<G, Language L> python_class(
    Emitter<G, L> out,
    String name,
    String base,
    String doc,
    String body
)
gen<G, Language L> javascript_class(
    Emitter<G, L> out,
    String name,
    String base,
    String doc,
    String body
)
```

```rlc
fun<G, Language L> runtime_classes(Emitter<G, L> out) -> String
```

The same, as an import needs them.

```rlc
fun<G, Language L> is_declared(Emitter<G, L> out, String name) -> Bool
```

```rlc
fun<G, Language L> declare(
    Emitter<G, L> out,
    Emitted made,
    String suggested,
    String doc
) -> Emitted
```

Declares the class of a widget, as `suggested` or with a number after it, or
finds one with the same base and body. A class that adds nothing to its base
is the base.

```rlc
fun<G, Language L> upper(Emitter<G, L> out, Byte c) -> Byte
fun<G, Language L> lower(Emitter<G, L> out, Byte c) -> Byte
```

```rlc
fun<G, Language L> camel_case(Emitter<G, L> out, String text) -> String
```

EndMove for "End move" or "end_move"

```rlc
fun<G, Language L> snake_case(Emitter<G, L> out, String text) -> String
```

end_move for "End move"

```rlc
fun<G, Language L> short_name(Emitter<G, L> out, StringLiteral name) -> String
```

The name of a type up to its template arguments: Grid for Grid\<3>.

```rlc
fun<G, Language L> joined(Emitter<G, L> out, String first, String second) -> String
```

`turn_count.value` for the field turn_count followed by value.

```rlc
fun<G, Language L> contains(
    Emitter<G, L> out,
    Vector<String> names,
    String name
) -> Bool
```

```rlc
fun<G, Language L> trimmed(Emitter<G, L> out, String text) -> String
```

Returns the text without the new lines at the end.

## The names of the game

```rlc
fun is_one_of(String name, StringLiteral words) -> Bool
```

Whether `name` is one of `words`, which are separated by spaces.

## The declared classes

```rlc
fun runtime_class_names() -> StringLiteral
```

The classes of the runtimes, which a generated class cannot be named as.

## Names

### PathSteps

```rlc
cls<Steps...> PathSteps:
    Steps steps...
```

### PathField

```rlc
cls<StringLiteral Name> PathField
```

A field step of a path, as path_steps gives it.

**Satisfies:** [`FieldStep`](#fieldstep).

#### Functions on PathField

```rlc
fun<StringLiteral Name> step_name(PathField<Name> step) -> StringLiteral
```

### FieldStep

```rlc
trait<T> FieldStep:
    fun step_name(T step) -> StringLiteral
```

A step of a path that is a field.

**Satisfied by:** [`PathField`](#pathfield).

### Functions

```rlc
fun steps_type(type P) -> type
```

```rlc
fun<Q> only_field_of(Q selector) -> StringLiteral
```

The name of the one field that a selector names, and "" when it does not name
exactly one.

```rlc
fun<Q> field_step(Q selector, StringLiteral location) -> StringLiteral
```

A selector names one field relative to the shown value. The original
simulation cursor still supplies all enclosing fields and indices.

```rlc
fun<V, Q> field_of(V value, Q selector, StringLiteral location) -> StringLiteral
```
