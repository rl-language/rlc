# The classes of ui/widget_classes.rl as JavaScript, for the canvas base
# classes of stdlib/ui/canvas/base.mjs. The game is read through the wrapper
# rlc --javascript writes.

import ui.widget_classes

cls JavaScript:
    Bool unused

fun<T> javascript_classes(T game) -> String:
    let language : JavaScript
    return widget_classes(game, language) + "\n"s

# ---- values

fun js_string(String text) -> String:
    return quoted(text)

fun js_string(StringLiteral text) -> String:
    return quoted(text)

# a color as CSS, or null for the theme
fun js_color(Color color) -> String:
    if color is Rgb:
        return "\"rgb("s + to_string(color.r) + ", "s + to_string(color.g) + ", "s + to_string(color.b) + ")\""s
    if color is Palette:
        if as_int(color) != 0:
            return js_string(palette_name(color))
    return "null"s

fun js_faces(Vector<Face> faces) -> String:
    let out = "["s
    let i = 0
    while i < faces.size():
        if i != 0:
            out.append(", ")
        out.append("["s + js_string(faces.get(i).text) + ", "s + js_color(faces.get(i).color) + "]"s)
        i = i + 1
    out.append("]")
    return out

fun js_strings(Vector<String> texts) -> String:
    let out = "["s
    let i = 0
    while i < texts.size():
        if i != 0:
            out.append(", ")
        out.append(js_string(texts.get(i)))
        i = i + 1
    out.append("]")
    return out

fun js_numbers(Vector<Int> numbers) -> String:
    let out = "["s
    let i = 0
    while i < numbers.size():
        if i != 0:
            out.append(", ")
        out.append(to_string(numbers.get(i)))
        i = i + 1
    out.append("]")
    return out

fun js_child(Child child) -> String:
    return "["s + child.name + ", "s + js_string(child.access) + "]"s

# ---- reading the game

fun root_value(JavaScript language) -> String:
    return "state.game"s

fun index_value(JavaScript language, Int position) -> String:
    return "this.indices["s + to_string(position) + "]"s

fun array_element(JavaScript language, String array, String index) -> String:
    return array + ".at("s + index + ")"s

fun vector_element(JavaScript language, String vector, String index) -> String:
    return "items("s + vector + ")["s + index + "]"s

fun read_number(JavaScript language, String value) -> String:
    return "as_number("s + value + ")"s

# ---- the module

gen class_text(JavaScript language, String name, String base, String doc, String body):
    """
    // @doc@
    @if body.size() == 0:
    class @name@ extends @base@ {}
    @end
    @if body.size() != 0:
    class @name@ extends @base@ {
      @body@
    }
    @end
    """

fun class_separator(JavaScript language) -> String:
    return "\n\n"s

gen module_text(JavaScript language, String declared, Child root, String theme):
    """
    // The canvas interface of the game, written by stdlib/ui/javascript_classes.rl.
    import {
      Node, Label, Paragraph, EnumLabel, Caption, Unseen, Cell, Ring, Filled, Picture, PictureOf, Button, Framed, FaceButton, LegalRow,
      Column, Row, Wrap, Titled, Layers, Styled, Boxed, Unmarked, Tooltip, When, OwnerOnly, Computed, ComputedFor, Disc, Polygon, Animation, Lasts, Delayed, Travels, Rises, Follows, Expands, Root, Grid, List, Scatter, Placed,
      Spots, Spot,
      as_text, as_number, items, call, pixel, callback, resultOf, select, look, selected,
    } from "./base.mjs";

    @declared@// the whole game
    export class Scene extends Root {
      static child = @js_child(root)@;
      @if theme.size() != 0:
      @theme@
      @end
    }

    export const build = Scene;
    """

# ---- leaves

gen label_body(JavaScript language, String source, StringLiteral prefix, StringLiteral method, StringLiteral suffix):
    """
    @if source != "value" or s(method) != "" or s(prefix) != "" or s(suffix) != "":
    text(value) {
      @if s(method) == "":
      return @js_string(prefix)@ + as_text(@source@) + @js_string(suffix)@;
      @end
      @if s(method) != "" and s(suffix) == "":
      return @js_string(prefix)@ + as_text(value.@method@());
      @end
      @if s(method) != "" and s(suffix) != "":
      return @js_string(prefix)@ + as_text(value.@method@()) + @js_string(suffix)@;
      @end
    }
    @end
    """

gen cell_body(JavaScript language, Vector<Face> faces, Int first):
    """
    static faces = @js_faces(faces)@;
    @if first != 0:
    static first = @first@;
    @end
    """

gen button_body(JavaScript language, String title):
    """
    static title = @js_string(title)@;
    """

gen ring_body(JavaScript language, Circle circle):
    """
    static radius = @circle.radius@;
    static width = @circle.width@;
    static color = @js_color(circle.color)@;
    """

gen filled_body(JavaScript language, Rectangle rectangle):
    """
    static size = [@rectangle.width@, @rectangle.height@];
    static color = @js_color(rectangle.color)@;
    """

gen picture_body(JavaScript language, StringLiteral file, Int width, Int height, Vector<String> names):
    """
    static file = @js_string(file)@;
    static size = [@width@, @height@];
    @if names.size() != 0:
    static names = @js_strings(names)@;
    @end
    """

gen enum_body(JavaScript language, Vector<String> names):
    """
    static names = @js_strings(names)@;
    """

# ---- containers

gen container_body(JavaScript language, Vector<Child> children):
    """
    static children = [
      @for i in range(children.size()):
      [@js_string(children.get(i).attribute)@, @children.get(i).name@, @js_string(children.get(i).access)@],
      @end
    ];
    """

gen tooltip_body(JavaScript language, String name, Vector<Child> children):
    """
    static selection = @js_string(name)@;
    @container_body(language, children)@
    """

gen titled_body(JavaScript language, String title, Child child):
    """
    static title = @js_string(title)@;
    static child = @js_child(child)@;
    """

fun js_style_entry(StringLiteral name, String value, String text):
    if text.size() != 0:
        text.append(", ")
    text.append(s(name) + ": "s + value)

fun js_size(StringLiteral name, Size given, String text):
    if given is Int:
        js_style_entry(name, to_string(given), text)

fun js_style(Sizes sizes) -> String:
    let text = ""s
    js_size("cell_size", sizes.cell, text)
    js_size("font_size", sizes.font, text)
    js_size("gap", sizes.gap, text)
    if s(sizes.face) != ""s:
        js_style_entry("font_face", js_string(sizes.face), text)
    if as_int(sizes.weight) == 1:
        js_style_entry("bold", "false"s, text)
    if as_int(sizes.weight) == 2:
        js_style_entry("bold", "true"s, text)
    if js_color(sizes.color) != "null"s:
        js_style_entry("text", js_color(sizes.color), text)
    return "{ "s + text + " }"s

fun js_theme(Colors colors) -> String:
    let text = ""s
    js_theme_color("background", colors.background, text)
    js_theme_color("text", colors.text, text)
    js_theme_color("cell", colors.button, text)
    js_theme_color("active", colors.active, text)
    js_theme_color("secondary", colors.secondary, text)
    js_theme_color("hover", colors.hover, text)
    js_theme_color("selected", colors.selected, text)
    return text

fun js_theme_color(StringLiteral name, Color color, String text):
    if js_color(color) != "null"s:
        js_style_entry(name, js_color(color), text)

gen theme_text_body(JavaScript language, String colors):
    """
    static theme = { @colors@ };
    """

fun theme_body(JavaScript language, Colors colors) -> String:
    if js_theme(colors).size() == 0:
        return ""s
    return theme_text_body(language, js_theme(colors))

gen paragraph_body(JavaScript language, Int width):
    """
    static width = @width@;
    """

gen boxed_body(JavaScript language, Area area, Vector<Child> children):
    """
    static size = [@area.width@, @area.height@];
    static padding = @area.padding@;
    static radius = @area.radius@;
    static color = @js_color(area.color)@;
    static border = @js_color(area.border)@;
    static centered = @area.centered@;
    @container_body(language, children)@
    """

gen result_body(JavaScript language, String name, Vector<String> arguments, Vector<Child> children):
    """
    @container_body(language, children)@

    result(state) {
      return @named_call("resultOf"s, js_string(name), arguments)@;
    }
    """

gen styled_body(JavaScript language, Sizes sizes, Vector<Child> children):
    """
    static style = @js_style(sizes)@;
    @container_body(language, children)@
    """

gen grid_body(JavaScript language, Int columns, Int count, Child item):
    """
    static columns = @columns@;
    static count = @count@;
    static item = @js_child(item)@;
    """

gen list_body(JavaScript language, Child item):
    """
    static item = @js_child(item)@;
    """

gen scatter_body(JavaScript language, String x, String y, Child item):
    """
    static x = @js_string(x)@;
    static y = @js_string(y)@;
    static item = @js_child(item)@;
    """

gen wrap_body(JavaScript language, Int width, Vector<Child> children):
    """
    static width = @width@;
    @container_body(language, children)@
    """

gen asking_body(JavaScript language, StringLiteral function, Bool whole_game, Bool viewer, Vector<Child> children):
    """
    static function = @js_string(function)@;
    @if whole_game:
    static whole_game = true;
    @end
    @if viewer:
    static asks_viewer = true;
    @end
    @container_body(language, children)@
    """

gen disc_body(JavaScript language, Circle circle, StringLiteral function, Bool whole_game, Bool viewer, Vector<Child> children):
    """
    static width = @circle.width@;
    static color = @js_color(circle.color)@;
    @asking_body(language, function, whole_game, viewer, children)@
    """

gen polygon_body(JavaScript language, Stroke stroke, StringLiteral function, Bool whole_game, Bool viewer, Vector<Child> children):
    """
    static width = @stroke.width@;
    static color = @js_color(stroke.color)@;
    @asking_body(language, function, whole_game, viewer, children)@
    """

gen placed_body(JavaScript language, Bool stack, String position, Child item):
    """
    @if stack:
    static stack = true;
    @end
    static item = @js_child(item)@;

    position(state, i) {
      return @position@;
    }
    """

# ---- the targets and the buttons of an action

fun choice_value(JavaScript language, Int position) -> String:
    return "this.choices["s + to_string(position) + "]"s

# the [low, high] pairs of the values, with high excluded
fun js_ranges(Vector<Int> lows, Vector<Int> highs) -> String:
    let out = "["s
    let i = 0
    while i < lows.size():
        if i != 0:
            out.append(", ")
        out.append("["s + to_string(lows.get(i)) + ", "s + to_string(highs.get(i)) + "]"s)
        i = i + 1
    out.append("]")
    return out

gen spots_body(JavaScript language, String action, Vector<Int> lows, Vector<Int> highs, Child item):
    """
    static makes = "@action@";
    static values = @js_ranges(lows, highs)@;
    static item = @item.name@;
    """

gen spot_body(JavaScript language, String position, Child content):
    """
    static content = @js_child(content)@;

    position(state) {
      return @position@;
    }
    """

gen face_body(JavaScript language, Child content, StringLiteral action, String field, ArgumentBounds bounds, Int value):
    """
    static children = [["content", @content.name@, @js_string(content.access)@]];

    shown_action(state) {
      const action = new state.rl.@action@();
      @if field.size() != 0 and bounds.bounded:
      action.@field@.value = @value@;
      @end
      @if field.size() != 0 and bounds.boolean:
      action.@field@ = @value@ !== 0;
      @end
      return action;
    }
    """

# ---- clicks

# the arguments of a call, where those that read a selection are in the
# variables arg0, arg1 and so on
fun js_arguments(Vector<String> arguments, Vector<Bool> optional) -> String:
    let out = ""s
    let i = 0
    while i < arguments.size():
        if optional.get(i):
            out.append(", arg"s + to_string(i))
        else:
            out.append(", "s + arguments.get(i))
        i = i + 1
    return out

# A Select click selects its argument. A click on a function of the game
# calls it, after its precondition. A click on an action builds the
# action, which the runtime applies when it is legal. Each is not legal
# while an argument that reads a selection has nothing selected.
gen click_body(JavaScript language, ResolvedClick click, Vector<String> arguments, Vector<Bool> optional):
    """
    if (button === @click.button@) {
      @if click.select and click.button == 0:
      return look(state, @js_string(click.name)@, @arguments.get(0)@);
      @end
      @if click.select and click.button != 0:
      return select(state, @js_string(click.name)@, @arguments.get(0)@);
      @end
      @if click.callback:
      @for i in range(arguments.size()):
      @if optional.get(i):
      const arg@i@ = @arguments.get(i)@;
      if (arg@i@ === null) return null;
      @end
      @end
      return callback(state, @js_string(click.name)@@js_arguments(arguments, optional)@);
      @end
      @if !click.callback and !click.select:
      @for i in range(arguments.size()):
      const @click.fields.get(i)@ = @arguments.get(i)@;
      @if optional.get(i):
      if (@click.fields.get(i)@ === null) return null;
      @end
      @if click.bounds.get(i).bounded:
      if (!(@click.bounds.get(i).low@ <= @click.fields.get(i)@ && @click.fields.get(i)@ < @click.bounds.get(i).high@)) return null;
      @end
      @end
      const action = new state.rl.@click.name@();
      @for i in range(arguments.size()):
      @if click.bounds.get(i).bounded:
      action.@click.paths.get(i)@.value = @click.fields.get(i)@;
      @end
      @if click.bounds.get(i).boolean:
      action.@click.paths.get(i)@ = @click.fields.get(i)@ !== 0;
      @end
      @if !click.bounds.get(i).bounded and !click.bounds.get(i).boolean:
      action.@click.paths.get(i)@ = @click.fields.get(i)@;
      @end
      @end
      return action;
      @end
    }
    """

gen selection_method(JavaScript language, String name, String value):
    """
    is_selected(state) {
      return selected(state, @js_string(name)@) === @value@;
    }
    """

fun selection_value(JavaScript language, String name) -> String:
    return "selected(state, "s + js_string(name) + ")"s

fun function_call(JavaScript language, String name, Vector<String> arguments) -> String:
    return named_call("call"s, js_string(name), arguments)

fun pixel_call(JavaScript language, String name, Vector<String> arguments) -> String:
    return named_call("pixel"s, js_string(name), arguments)

fun pair(JavaScript language, String x, String y) -> String:
    return "["s + x + ", "s + y + "]"s

fun viewer_value(JavaScript language) -> String:
    return "state.viewer"s

gen clicks_body(JavaScript language, Vector<Int> buttons, Vector<String> clicks):
    """
    static buttons = @js_numbers(buttons)@;

    action(state, button) {
      @for i in range(clicks.size()):
      @clicks.get(i)@
      @end
      return null;
    }
    """

fun js_clicks(Int count) -> String:
    let out = ""s
    let i = 0
    while i < count:
        if i != 0:
            out.append(", ")
        out.append("this.click"s + to_string(i) + "(state, button)"s)
        i = i + 1
    return out

gen first_legal_body(JavaScript language, Vector<Int> buttons, Vector<String> clicks):
    """
    static buttons = @js_numbers(buttons)@;

    @for i in range(clicks.size()):
    click@i@(state, button) {
      @clicks.get(i)@
      return null;
    }

    @end
    action(state, button) {
      return this.first_legal(state, @js_clicks(clicks.size())@);
    }
    """

# ---- animations

gen animation_body(JavaScript language, String action, StringLiteral function, Bool many, Child item):
    """
    static before = @js_string(action)@;
    static function = @js_string(function)@;
    @if many:
    static many = true;
    @end
    static item = @js_child(item)@;
    """

gen timed_body(JavaScript language, Int milliseconds, Vector<Child> children):
    """
    static milliseconds = @milliseconds@;
    @container_body(language, children)@
    """

gen travels_body(JavaScript language, StringLiteral start, StringLiteral end, Vector<Child> children):
    """
    static start = @js_string(start)@;
    static end = @js_string(end)@;
    @container_body(language, children)@
    """

gen rises_body(JavaScript language, StringLiteral at, Int pixels, Vector<Child> children):
    """
    static start = @js_string(at)@;
    static pixels = @pixels@;
    @container_body(language, children)@
    """

gen follows_body(JavaScript language, StringLiteral function, Vector<Child> children):
    """
    static function = @js_string(function)@;
    @container_body(language, children)@
    """

gen expands_body(JavaScript language, StringLiteral at, Circle circle):
    """
    static start = @js_string(at)@;
    @ring_body(language, circle)@
    """
