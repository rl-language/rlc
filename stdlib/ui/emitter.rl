# The source of an interface while it is written: a class for each distinct
# widget, in Python for pygame or in JavaScript for a browser.
#
# A widget (see `ui.emittable`) writes the fields and the methods of its class
# with the functions here. They write the syntax of the language, so most
# widgets are the same for both:
#
#     let made = widget_class("Ring"s, "ring"s)
#     add_field(out, made, "radius", to_string(C.radius))
#
# Change the generated radius from 10 to 20 pixels.
#
# | Before | After |
# | --- | --- |
# | ![emitter before](../../imgs/ui/reference/emitter_before.png) | ![emitter after](../../imgs/ui/reference/emitter_after.png) |
#
# This is `radius = 20` in Python and `static radius = 20;` in JavaScript.

import string
import collections.vector
import diagnostics
import export
import enum_utils
import ui.theme
import ui.values

# The languages in which an interface can be written.
enum Language:
    python
    javascript

# A widget inside of another: the attribute that holds it, its class, and the
# fields that lead from the value of its parent to its own, as
# `turn_count.value`, or nothing for the same value.
cls Child:
    String attribute
    String name
    String access

# The class of a widget. While it is `pending` it is still to be declared, with
# `base` and `body`.
cls Emitted:
    Child child
    Bool pending
    String base
    String body
    # a text that names the class better than its path, as "End move"
    String caption

# How the interface computes a number, as `value_code` returns it.
cls ValueCode:
    # the text, as `self.indices[0]`
    String code
    # The number can be missing, as `Selected` while nothing is selected. A click
    # does nothing then.
    Bool optional
    # it is an `OwnValue`: each button has its own number
    Bool own

# A click on a widget, checked: the button of the mouse, where 0 is the mouse
# over the widget, and what it does.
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

# A widget that takes clicks, with the code of what they do.
cls SceneTarget:
    StringLiteral widget
    Vector<ResolvedClick> clicks

# A rule of `simulation_events` that looks for its widget.
cls EventMatch:
    StringLiteral location
    StringLiteral simulation
    Bool found
    StringLiteral first

# The interface of the game G, in the language L.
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

# Whether the interface is written in Python.
fun<G, Language L> is_python(Emitter<G, L> out) -> Bool:
    return as_int(L) == as_int(Language::python)

# Returns `python` or `javascript`, whichever the interface is written in.
fun<G, Language L> either(Emitter<G, L> out, StringLiteral python, StringLiteral javascript) -> String:
    if is_python(out):
        return s(python)
    return s(javascript)

# Lists a widget among those that take clicks.
fun<G, Language L> record_target(Emitter<G, L> out, StringLiteral widget, Vector<ResolvedClick> clicks):
    if clicks.size() == 0:
        return
    let target : SceneTarget
    target.widget = widget
    target.clicks = clicks
    out.targets.append(target)

# ---- values

# A text between double quotes, as both languages read it.
fun<G, Language L> quoted(Emitter<G, L> out, String text) -> String:
    let result = "\""s
    let i = 0
    while i < text.size():
        let c = text.get(i)
        if c == '"' or c == '\\':
            result.append('\\')
        if c == '\n':
            result.append("\\n")
        else:
            result.append(c)
        i = i + 1
    result.append('"')
    return result

fun<G, Language L> quoted(Emitter<G, L> out, StringLiteral text) -> String:
    return quoted(out, s(text))

# Joins texts with commas.
fun<G, Language L> comma_separated(Emitter<G, L> out, Vector<String> parts) -> String:
    let result = ""s
    let i = 0
    while i < parts.size():
        if i != 0:
            result.append(", ")
        result.append(parts.get(i))
        i = i + 1
    return result

fun<G, Language L> list_code(Emitter<G, L> out, Vector<String> parts) -> String:
    return "["s + comma_separated(out, parts) + "]"s

# A list of texts, as `["a", "b"]`.
fun<G, Language L> texts_code(Emitter<G, L> out, Vector<String> texts) -> String:
    let parts : Vector<String>
    for text in texts:
        parts.append(quoted(out, text))
    return list_code(out, parts)

fun<G, Language L> bool_code(Emitter<G, L> out, Bool value) -> String:
    if value:
        return either(out, "True", "true")
    return either(out, "False", "false")

# A few values together: `(a, b)` in Python and `[a, b]` in JavaScript.
fun<G, Language L> tuple_code(Emitter<G, L> out, Vector<String> parts) -> String:
    if !is_python(out):
        return list_code(out, parts)
    if parts.size() == 1:
        return "("s + parts.get(0) + ",)"s
    return "("s + comma_separated(out, parts) + ")"s

fun<G, Language L> pair_code(Emitter<G, L> out, String first, String second) -> String:
    let parts : Vector<String>
    parts.append(first)
    parts.append(second)
    return tuple_code(out, parts)

# A color: its name, its numbers, or nothing for that of the theme.
fun<G, Language L> color_code(Emitter<G, L> out, Color color) -> String:
    if color is Rgb:
        let numbers = to_string(color.r) + ", "s + to_string(color.g) + ", "s + to_string(color.b)
        if color.transparency < 0 or color.transparency > 100:
            error_at(out.scene_location, "the transparency of an Rgb goes from 0 to 100"s)
        if color.transparency != 0:
            let opaque = 100 - color.transparency
            if is_python(out):
                return "("s + numbers + ", "s + to_string(opaque * 255 / 100) + ")"s
            return "\"rgba("s + numbers + ", "s + to_string(opaque) + "%)\""s
        if is_python(out):
            return "("s + numbers + ")"s
        return "\"rgb("s + numbers + ")\""s
    if color is Palette:
        if as_int(color) != 0:
            return quoted(out, color.as_string_literal())
    return either(out, "None", "null")

# Adds `name` to the entries of a `dictionary_code`.
fun<G, Language L> add_entry(Emitter<G, L> out, Vector<String> entries, StringLiteral name, String code):
    entries.append(s(name) + either(out, "=", ": ") + code)

# As `add_entry`, for a color that is not that of the theme.
fun<G, Language L> add_color(Emitter<G, L> out, Vector<String> entries, StringLiteral name, Color color):
    let code = color_code(out, color)
    if code != either(out, "None", "null"):
        add_entry(out, entries, name, code)

fun<G, Language L> dictionary_code(Emitter<G, L> out, Vector<String> entries) -> String:
    if is_python(out):
        return "dict("s + comma_separated(out, entries) + ")"s
    return "{ "s + comma_separated(out, entries) + " }"s

# ---- the names of the game

# A name of the game can be a word of the language, as `from` in Python. The
# wrappers that rlc --python and rlc --javascript write add an underscore to
# it, and an interface must do the same to read them. The lists here are those
# of lib/conversions/src/ReservedNames.cpp and RLCToJavaScript.cpp.

# Whether `name` is one of `words`, which are separated by spaces.
fun is_one_of(String name, StringLiteral words) -> Bool:
    let i = 0
    while words[i] != '\0':
        let length = 0
        let same = true
        while words[i] != '\0' and words[i] != ' ':
            if length >= name.size():
                same = false
            else if name.get(length) != words[i]:
                same = false
            length = length + 1
            i = i + 1
        if same and length == name.size() and length != 0:
            return true
        if words[i] == ' ':
            i = i + 1
    return false

# Whether `name` is a keyword of the language.
fun<G, Language L> is_keyword(Emitter<G, L> out, String name) -> Bool:
    if is_python(out):
        return is_one_of(name, "False None True and as assert async await break class continue def del elif else except finally for from global if import in is lambda nonlocal not or pass raise return try while with yield")
    return is_one_of(name, "await break case catch class const continue debugger default delete do else enum export extends false finally for function if import in instanceof new null return super switch this throw true try typeof var void while with yield let static implements interface package private protected public arguments eval undefined NaN Infinity then")

# The name of a field or of a method in the wrapper. A keyword can be one in
# JavaScript, but not what every value of the wrapper has.
fun<G, Language L> member_name(Emitter<G, L> out, String name) -> String:
    let reserved = false
    if is_python(out):
        reserved = is_keyword(out, name) or is_one_of(name, "ctypes builtins")
    else:
        reserved = is_one_of(name, "constructor dispose clone toString owned disposed __proto__ valueOf toJSON then")
    if reserved:
        return name + "_"s
    return name

fun<G, Language L> member_name(Emitter<G, L> out, StringLiteral name) -> String:
    return member_name(out, s(name))

# The `member_name` of each field of a path, as `position.from_` for
# `position.from`.
fun<G, Language L> member_path(Emitter<G, L> out, String path) -> String:
    let result = ""s
    let name = ""s
    let i = 0
    while i < path.size():
        if path.get(i) == '.':
            result.append(member_name(out, name) + "."s)
            name = ""s
        else:
            name.append(path.get(i))
        i = i + 1
    return result + member_name(out, name)

# The name of a class in the wrapper.
fun<G, Language L> class_name(Emitter<G, L> out, StringLiteral name) -> String:
    let result = s(name)
    let reserved = is_keyword(out, result)
    if is_python(out):
        reserved = reserved or is_one_of(result, "lib ctypes builtins wrappers signatures")
    else:
        reserved = reserved or is_one_of(result, "any asserts bigint boolean infer keyof never number object readonly string symbol unique unknown load RLError PreconditionError DisposedError RLValue RLArray RLAlternative RLEnum")
    if reserved:
        return result + "_"s
    return result

# Whether a method that makes an action cannot have a variable with this name,
# because it is a keyword or because the method uses the name for something
# else.
fun<G, Language L> is_taken_in_methods(Emitter<G, L> out, String name) -> Bool:
    if is_keyword(out, name):
        return true
    return is_one_of(name, "self state button action selected call pixel items as_number")

# ---- reading the game

# The state of the game.
fun<G, Language L> root_code(Emitter<G, L> out) -> String:
    return either(out, "state.state", "state.game")

# The position of the element shown, in the collection number `position`
# around the widget, starting from the outermost.
fun<G, Language L> index_code(Emitter<G, L> out, Int position) -> String:
    return either(out, "self.indices[", "this.indices[") + to_string(position) + "]"s

# The value of the argument number `position` that a target of ActionSpots
# stands for.
fun<G, Language L> choice_code(Emitter<G, L> out, Int position) -> String:
    return either(out, "self.choices[", "this.choices[") + to_string(position) + "]"s

fun<G, Language L> array_element(Emitter<G, L> out, String array, String index) -> String:
    if array.size() == 0:
        return ""s
    if is_python(out):
        return array + "["s + index + "]"s
    return array + ".at("s + index + ")"s

fun<G, Language L> vector_element(Emitter<G, L> out, String vector, String index) -> String:
    if vector.size() == 0:
        return ""s
    return "items("s + vector + ")["s + index + "]"s

# Free functions are looked up on the module. Methods carry the wrapper
# spelling and the original precondition name, and take their receiver first.
fun<G, Language L> called(Emitter<G, L> out, StringLiteral name, Bool member) -> String:
    export_always(name)
    if member:
        return "["s + quoted(out, member_name(out, name)) + ", "s + quoted(out, "can_"s + s(name)) + "]"s
    return quoted(out, name)

# A runtime helper takes a generated function reference or a selection key.
fun<G, Language L> helper_call(Emitter<G, L> out, StringLiteral helper, String target, Vector<String> arguments) -> String:
    let code = s(helper) + "(state, "s + target
    for given in arguments:
        code.append(", "s + given)
    code.append(")")
    return code

# The number that a function of the game returns, which is missing when the
# function cannot be called or an argument is missing.
fun<G, Language L> call_code(Emitter<G, L> out, StringLiteral name, Bool member, Vector<String> arguments) -> String:
    return helper_call(out, "call", called(out, name, member), arguments)

# What a function of the game returns, when it is not a number.
fun<G, Language L> result_code(Emitter<G, L> out, StringLiteral name, Bool member, Vector<String> arguments) -> String:
    if is_python(out):
        return helper_call(out, "call", called(out, name, member), arguments)
    return helper_call(out, "resultOf", called(out, name, member), arguments)

# ---- the class of a widget

# Starts the class of a widget. `base` is a class of the runtimes,
# rlc.pygame_ui.base and ui/canvas/base.mjs, and `attribute` is what the class
# around it calls the widget.
fun<G, Language L> widget_class(Emitter<G, L> out, StringLiteral base, StringLiteral attribute) -> Emitted:
    return widget_class(out, base, s(attribute))

fun<G, Language L> widget_class(Emitter<G, L> out, StringLiteral base, String attribute) -> Emitted:
    let made : Emitted
    made.pending = true
    made.base = s(base)
    made.child.attribute = attribute
    return made

fun<G, Language L> field_text(Emitter<G, L> out, StringLiteral name, String code) -> String:
    if is_python(out):
        return s(name) + " = "s + code
    return "static "s + s(name) + " = "s + code + ";"s

# Adds a field to a class.
fun<G, Language L> add_field(Emitter<G, L> out, Emitted made, StringLiteral name, String code):
    if made.body.size() != 0:
        made.body.append("\n")
    made.body.append(field_text(out, name, code))

# Adds methods, or other text, to a class, after a blank line.
fun<G, Language L> add_text(Emitter<G, L> out, Emitted made, String text):
    if made.body.size() != 0:
        made.body.append("\n\n")
    made.body.append(trimmed(out, text))

gen<G, Language L> python_method(Emitter<G, L> out, StringLiteral name, String parameters, String code):
    """
    def @name@(self, @parameters@):
        return @code@
    """

gen<G, Language L> javascript_method(Emitter<G, L> out, StringLiteral name, String parameters, String code):
    """
    @name@(@parameters@) {
      return @code@;
    }
    """

# Adds a method that returns `code`.
fun<G, Language L> add_method(Emitter<G, L> out, Emitted made, StringLiteral name, StringLiteral parameters, String code):
    if is_python(out):
        add_text(out, made, python_method(out, name, s(parameters), code))
    else:
        add_text(out, made, javascript_method(out, name, s(parameters), code))

fun<G, Language L> child_code(Emitter<G, L> out, Child child) -> String:
    return pair_code(out, child.name, quoted(out, child.access))

fun<G, Language L> named_child_code(Emitter<G, L> out, Child child) -> String:
    let parts : Vector<String>
    parts.append(quoted(out, child.attribute))
    parts.append(child.name)
    parts.append(quoted(out, child.access))
    return tuple_code(out, parts)

# Adds the field with the widgets inside of a class.
fun<G, Language L> add_children(Emitter<G, L> out, Emitted made, Vector<Child> children):
    let code = "[\n"s
    for child in children:
        code.append(either(out, "    ", "  ") + named_child_code(out, child) + ",\n"s)
    code.append("]")
    add_field(out, made, "children", code)

# ---- the declared classes

gen<G, Language L> python_class(Emitter<G, L> out, String name, String base, String doc, String body):
    """
    # @doc@
    class @name@(@base@):
        @body@
    """

gen<G, Language L> javascript_class(Emitter<G, L> out, String name, String base, String doc, String body):
    """
    // @doc@
    class @name@ extends @base@ {
      @body@
    }
    """

# The classes of the runtimes, which a generated class cannot be named as.
fun runtime_class_names() -> StringLiteral:
    return "Node Label Paragraph EnumLabel Caption Unseen Square Ring Filled Picture PictureOf Button Framed ContentButton LegalRow Column Row Wrap Titled Layers WithSizes WithButtons Boxed Unmarked InputBlocking Tooltip WithTooltip Scaled Viewport When Switch CurrentValue OwnerOnly Computed ComputedFor Tinted Disc Polygon Animation Lasts Delayed Travels Rises Follows Expands Root Grid List Scatter Placed Spots Spot"

# The same, as an import needs them.
fun<G, Language L> runtime_classes(Emitter<G, L> out) -> String:
    let names = ""s
    for c in s(runtime_class_names()):
        if c == ' ':
            names.append(",")
        names.append(c)
    return names

fun<G, Language L> is_declared(Emitter<G, L> out, String name) -> Bool:
    if is_one_of(name, runtime_class_names()):
        return true
    for taken in out.names:
        if taken == name:
            return true
    return false

# Declares the class of a widget, as `suggested` or with a number after it, or
# finds one with the same base and body. A class that adds nothing to its base
# is the base.
fun<G, Language L> declare(Emitter<G, L> out, Emitted made, String suggested, String doc) -> Emitted:
    made.pending = false
    if made.body.size() == 0:
        made.child.name = made.base
        return made
    let key = made.base + "\n"s + made.body
    let i = 0
    while i < out.keys.size():
        if out.keys.get(i) == key:
            made.child.name = out.names.get(i)
            return made
        i = i + 1
    # the classes suggested with this name before have the numbers up to n
    let n = 1
    for asked in out.suggestions:
        n = n + int(asked == suggested)
    out.suggestions.append(suggested)
    let name = suggested
    if n != 1:
        name = suggested + to_string(n)
    while is_declared(out, name):
        n = n + 1
        name = suggested + to_string(n)
    out.keys.append(key)
    out.names.append(name)
    if is_python(out):
        out.module.append(trimmed(out, python_class(out, name, made.base, doc, made.body)) + "\n\n\n"s)
    else:
        out.module.append(trimmed(out, javascript_class(out, name, made.base, doc, made.body)) + "\n\n"s)
    made.child.name = name
    return made

# ---- names

fun<G, Language L> upper(Emitter<G, L> out, Byte c) -> Byte:
    if c >= 'a' and c <= 'z':
        return c - byte(32)
    return c

fun<G, Language L> lower(Emitter<G, L> out, Byte c) -> Byte:
    if c >= 'A' and c <= 'Z':
        return c + byte(32)
    return c

# EndMove for "End move" or "end_move"
fun<G, Language L> camel_case(Emitter<G, L> out, String text) -> String:
    let result = ""s
    let capital = true
    let i = 0
    while i < text.size():
        let c = text.get(i)
        if is_alphanumeric(c):
            if capital:
                result.append(upper(out, c))
            else:
                result.append(c)
            capital = false
        else:
            capital = true
        i = i + 1
    return result

# end_move for "End move"
fun<G, Language L> snake_case(Emitter<G, L> out, String text) -> String:
    let result = ""s
    let separate = false
    let i = 0
    while i < text.size():
        let c = text.get(i)
        if is_alphanumeric(c):
            if separate and result.size() != 0:
                result.append('_')
            result.append(lower(out, c))
            separate = false
        else:
            separate = true
        i = i + 1
    return result

# The name of a type up to its template arguments: Grid for Grid<3>.
fun<G, Language L> short_name(Emitter<G, L> out, StringLiteral name) -> String:
    let text = s(name)
    let result = ""s
    let i = 0
    while i < text.size() and text.get(i) != '<' and text.get(i) != '[':
        result.append(text.get(i))
        i = i + 1
    return result

# `turn_count.value` for the field turn_count followed by value.
fun<G, Language L> joined(Emitter<G, L> out, String first, String second) -> String:
    if first.size() == 0:
        return second
    if second.size() == 0:
        return first
    return first + "."s + second

fun<G, Language L> contains(Emitter<G, L> out, Vector<String> names, String name) -> Bool:
    for taken in names:
        if taken == name:
            return true
    return false

# Returns the text without the new lines at the end.
fun<G, Language L> trimmed(Emitter<G, L> out, String text) -> String:
    while text.size() != 0 and text.get(text.size() - 1) == '\n':
        text.drop_back(1)
    return text

cls<Steps...> PathSteps:
    Steps steps...

fun steps_type(type P) -> type:
    return PathSteps<path_steps(P)...>

# A field step of a path, as path_steps gives it.
cls<StringLiteral Name> PathField:
    Bool unused

# A step of a path that is a field.
trait<T> FieldStep:
    fun step_name(T step) -> StringLiteral

fun<StringLiteral Name> step_name(PathField<Name> step) -> StringLiteral:
    return Name

# The name of the one field that a selector names, and "" when it does not name
# exactly one.
fun<Q> only_field_of(Q selector) -> StringLiteral:
    let steps : steps_type(Q)
    let count = 0
    let field_name = ""
    for step of steps:
        if step is FieldStep:
            field_name = step_name(step)
        count = count + 1
    if count != 1:
        return ""
    return field_name

# A selector names one field relative to the shown value. The original
# simulation cursor still supplies all enclosing fields and indices.
fun<Q> field_step(Q selector, StringLiteral location) -> StringLiteral:
    let field_name = only_field_of(selector)
    if s(field_name) == "":
        error_at(location, "expected a path to one field of the shown type")
    return field_name

fun<V, Q> field_of(V value, Q selector, StringLiteral location) -> StringLiteral:
    if !(value is path_root(Q)):
        error_at(location, "field path must start at the shown type "s + s(type_name(V)))
    let name = field_step(selector, location)
    if !has_field(value, selector):
        error_at(location, s(type_name(V)) + " has no field named "s + s(name))
    return name
