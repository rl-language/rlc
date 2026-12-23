# The classes of ui/widget_classes.rl as Python, for the pygame base
# classes of python/rlc/pygame_ui/base.py.

import ui.widget_classes
import ui.python_values

cls Python:
    Bool unused

fun<T> python_classes(T game) -> String:
    let language : Python
    return widget_classes(game, language) + "\n"s

# ---- reading the game

fun root_value(Python language) -> String:
    return "state.state"s

fun index_value(Python language, Int position) -> String:
    return "self.indices["s + to_string(position) + "]"s

fun array_element(Python language, String array, String index) -> String:
    return array + "["s + index + "]"s

fun vector_element(Python language, String vector, String index) -> String:
    return "items("s + vector + ")["s + index + "]"s

fun read_number(Python language, String value) -> String:
    return "as_number("s + value + ")"s

# ---- the module

gen class_text(Python language, String name, String base, String doc, String body):
    """
    # @doc@
    class @name@(@base@):
        @if body.size() == 0:
        pass
        @end
        @if body.size() != 0:
        @body@
        @end
    """

fun class_separator(Python language) -> String:
    return "\n\n\n"s

gen module_text(Python language, String declared, Child root, String theme):
    """
    # The pygame interface of the game, written by stdlib/ui/python_classes.rl.
    from rlc.pygame_ui.base import *


    @declared@# the whole game
    class Scene(Root):
        child = (@root.name@, @py_string(root.access)@)
        @if theme.size() != 0:
        @theme@
        @end


    build = Scene
    """

# ---- leaves

gen label_body(Python language, String source, StringLiteral prefix, StringLiteral method, StringLiteral suffix):
    """
    @if source != "value" or s(method) != "" or s(prefix) != "" or s(suffix) != "":
    def text(self, value):
        @if s(method) == "":
        return @py_string(prefix)@ + as_text(@source@) + @py_string(suffix)@
        @end
        @if s(method) != "" and s(suffix) == "":
        return @py_string(prefix)@ + as_text(value.@method@())
        @end
        @if s(method) != "" and s(suffix) != "":
        return @py_string(prefix)@ + as_text(value.@method@()) + @py_string(suffix)@
        @end
    @end
    """

gen cell_body(Python language, Vector<Face> faces, Int first):
    """
    faces = @py_faces(faces)@
    @if first != 0:
    first = @first@
    @end
    """

gen button_body(Python language, String title):
    """
    title = @py_string(title)@
    """

gen ring_body(Python language, Circle circle):
    """
    radius = @circle.radius@
    width = @circle.width@
    color = @py_color(circle.color)@
    """

gen filled_body(Python language, Rectangle rectangle):
    """
    size = (@rectangle.width@, @rectangle.height@)
    color = @py_color(rectangle.color)@
    """

gen picture_body(Python language, StringLiteral file, Int width, Int height, Vector<String> names):
    """
    file = @py_string(file)@
    size = (@width@, @height@)
    @if names.size() != 0:
    names = @py_strings(names)@
    @end
    """

gen enum_body(Python language, Vector<String> names):
    """
    names = @py_strings(names)@
    """

# ---- containers

fun py_child(Child child) -> String:
    return "("s + child.name + ", "s + py_string(child.access) + ")"s

gen container_body(Python language, Vector<Child> children):
    """
    children = [
        @for i in range(children.size()):
        (@py_string(children.get(i).attribute)@, @children.get(i).name@, @py_string(children.get(i).access)@),
        @end
    ]
    """

gen tooltip_body(Python language, String name, Vector<Child> children):
    """
    name = @py_string(name)@
    @container_body(language, children)@
    """

gen titled_body(Python language, String title, Child child):
    """
    title = @py_string(title)@
    child = @py_child(child)@
    """

fun py_style_entry(StringLiteral name, String value, String text):
    if text.size() != 0:
        text.append(", ")
    text.append(s(name) + "="s + value)

fun py_size(StringLiteral name, Size given, String text):
    if given is Int:
        py_style_entry(name, to_string(given), text)

fun py_style(Sizes sizes) -> String:
    let text = ""s
    py_size("cell_size", sizes.cell, text)
    py_size("font_size", sizes.font, text)
    py_size("gap", sizes.gap, text)
    if s(sizes.face) != ""s:
        py_style_entry("font_face", py_string(sizes.face), text)
    if as_int(sizes.weight) == 1:
        py_style_entry("bold", "False"s, text)
    if as_int(sizes.weight) == 2:
        py_style_entry("bold", "True"s, text)
    if py_color(sizes.color) != "None"s:
        py_style_entry("text", py_color(sizes.color), text)
    return "dict("s + text + ")"s

fun py_theme(Colors colors) -> String:
    let text = ""s
    py_theme_color("background", colors.background, text)
    py_theme_color("text", colors.text, text)
    py_theme_color("cell", colors.button, text)
    py_theme_color("active", colors.active, text)
    py_theme_color("secondary", colors.secondary, text)
    py_theme_color("hover", colors.hover, text)
    py_theme_color("selected", colors.selected, text)
    return text

fun py_theme_color(StringLiteral name, Color color, String text):
    if py_color(color) != "None"s:
        py_style_entry(name, py_color(color), text)

gen theme_text_body(Python language, String colors):
    """
    theme = dict(@colors@)
    """

fun theme_body(Python language, Colors colors) -> String:
    if py_theme(colors).size() == 0:
        return ""s
    return theme_text_body(language, py_theme(colors))

gen paragraph_body(Python language, Int width):
    """
    width = @width@
    """

fun py_bool(Bool value) -> String:
    if value:
        return "True"s
    return "False"s

gen boxed_body(Python language, Area area, Vector<Child> children):
    """
    size = (@area.width@, @area.height@)
    padding = @area.padding@
    radius = @area.radius@
    color = @py_color(area.color)@
    border = @py_color(area.border)@
    centered = @py_bool(area.centered)@
    @container_body(language, children)@
    """

gen result_body(Python language, String name, Vector<String> arguments, Vector<Child> children):
    """
    @container_body(language, children)@

    def result(self, state):
        return @named_call("call"s, py_string(name), arguments)@
    """

gen styled_body(Python language, Sizes sizes, Vector<Child> children):
    """
    style = @py_style(sizes)@
    @container_body(language, children)@
    """

gen grid_body(Python language, Int columns, Int count, Child item):
    """
    columns = @columns@
    count = @count@
    item = @py_child(item)@
    """

gen list_body(Python language, Child item):
    """
    item = @py_child(item)@
    """

gen scatter_body(Python language, String x, String y, Child item):
    """
    x, y = @py_string(x)@, @py_string(y)@
    item = @py_child(item)@
    """

gen wrap_body(Python language, Int width, Vector<Child> children):
    """
    width = @width@
    @container_body(language, children)@
    """

gen asking_body(Python language, StringLiteral function, Bool whole_game, Bool viewer, Vector<Child> children):
    """
    function = @py_string(function)@
    @if whole_game:
    whole_game = True
    @end
    @if viewer:
    asks_viewer = True
    @end
    @container_body(language, children)@
    """

gen disc_body(Python language, Circle circle, StringLiteral function, Bool whole_game, Bool viewer, Vector<Child> children):
    """
    width = @circle.width@
    color = @py_color(circle.color)@
    @asking_body(language, function, whole_game, viewer, children)@
    """

gen polygon_body(Python language, Stroke stroke, StringLiteral function, Bool whole_game, Bool viewer, Vector<Child> children):
    """
    width = @stroke.width@
    color = @py_color(stroke.color)@
    @asking_body(language, function, whole_game, viewer, children)@
    """

gen placed_body(Python language, Bool stack, String position, Child item):
    """
    @if stack:
    stack = True
    @end
    item = @py_child(item)@

    def position(self, state, i):
        return @position@
    """

# ---- the targets and the buttons of an action

fun choice_value(Python language, Int position) -> String:
    return "self.choices["s + to_string(position) + "]"s

fun py_ranges(Vector<Int> lows, Vector<Int> highs) -> String:
    let out = "["s
    let i = 0
    while i < lows.size():
        if i != 0:
            out.append(", ")
        out.append("range("s + to_string(lows.get(i)) + ", "s + to_string(highs.get(i)) + ")"s)
        i = i + 1
    out.append("]")
    return out

gen spots_body(Python language, String action, Vector<Int> lows, Vector<Int> highs, Child item):
    """
    makes = "@action@"
    values = @py_ranges(lows, highs)@
    item = @item.name@
    """

gen spot_body(Python language, String position, Child content):
    """
    content = @py_child(content)@

    def position(self, state):
        return @position@
    """

gen face_body(Python language, Child content, StringLiteral action, String field, ArgumentBounds bounds, Int value):
    """
    children = [("content", @content.name@, @py_string(content.access)@)]

    def shown_action(self, state):
        action = state.module.@action@()
        @if field.size() != 0 and bounds.bounded:
        action.@field@.value = @value@
        @end
        @if field.size() != 0 and bounds.boolean:
        action.@field@ = @value@ != 0
        @end
        return action
    """

# ---- clicks

fun py_buttons(Vector<Int> buttons) -> String:
    let out = "("s
    let i = 0
    while i < buttons.size():
        out.append(to_string(buttons.get(i)) + ", "s)
        i = i + 1
    if buttons.size() > 1:
        out.drop_back(2)
    else:
        out.drop_back(1)
    return out + ")"s

# the arguments of a call, where those that read a selection are in the
# variables arg0, arg1 and so on
fun py_arguments(Vector<String> arguments, Vector<Bool> optional) -> String:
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
gen click_body(Python language, ResolvedClick click, Vector<String> arguments, Vector<Bool> optional):
    """
    if button == @click.button@:
        @if click.select and click.button == 0:
        return look(state, @py_string(click.name)@, @arguments.get(0)@)
        @end
        @if click.select and click.button != 0:
        return select(state, @py_string(click.name)@, @arguments.get(0)@)
        @end
        @if click.callback:
        @for i in range(arguments.size()):
        @if optional.get(i):
        arg@i@ = @arguments.get(i)@
        if arg@i@ is None:
            return None
        @end
        @end
        return callback(state, @py_string(click.name)@@py_arguments(arguments, optional)@)
        @end
        @if !click.callback and !click.select:
        @for i in range(arguments.size()):
        @click.fields.get(i)@ = @arguments.get(i)@
        @if optional.get(i):
        if @click.fields.get(i)@ is None:
            return None
        @end
        @if click.bounds.get(i).bounded:
        if not @click.bounds.get(i).low@ <= @click.fields.get(i)@ < @click.bounds.get(i).high@:
            return None
        @end
        @end
        action = state.module.@click.name@()
        @for i in range(arguments.size()):
        @if click.bounds.get(i).bounded:
        action.@click.paths.get(i)@.value = @click.fields.get(i)@
        @end
        @if click.bounds.get(i).boolean:
        action.@click.paths.get(i)@ = @click.fields.get(i)@ != 0
        @end
        @if !click.bounds.get(i).bounded and !click.bounds.get(i).boolean:
        action.@click.paths.get(i)@ = @click.fields.get(i)@
        @end
        @end
        return action
        @end
    """

gen selection_method(Python language, String name, String value):
    """
    def is_selected(self, state):
        return selected(state, @py_string(name)@) == @value@
    """

fun selection_value(Python language, String name) -> String:
    return "selected(state, "s + py_string(name) + ")"s

fun function_call(Python language, String name, Vector<String> arguments) -> String:
    return named_call("call"s, py_string(name), arguments)

fun pixel_call(Python language, String name, Vector<String> arguments) -> String:
    return named_call("pixel"s, py_string(name), arguments)

fun pair(Python language, String x, String y) -> String:
    return x + ", "s + y

fun viewer_value(Python language) -> String:
    return "state.viewer"s

gen clicks_body(Python language, Vector<Int> buttons, Vector<String> clicks):
    """
    buttons = @py_buttons(buttons)@

    def action(self, state, button):
        @for i in range(clicks.size()):
        @clicks.get(i)@
        @end
        return None
    """

fun py_clicks(Int count) -> String:
    let out = ""s
    let i = 0
    while i < count:
        if i != 0:
            out.append(", ")
        out.append("self.click"s + to_string(i) + "(state, button)"s)
        i = i + 1
    return out

gen first_legal_body(Python language, Vector<Int> buttons, Vector<String> clicks):
    """
    buttons = @py_buttons(buttons)@

    @for i in range(clicks.size()):
    def click@i@(self, state, button):
        @clicks.get(i)@
        return None

    @end
    def action(self, state, button):
        return self.first_legal(state, @py_clicks(clicks.size())@)
    """

# ---- animations

gen animation_body(Python language, String action, StringLiteral function, Bool many, Child item):
    """
    before = @py_string(action)@
    function = @py_string(function)@
    @if many:
    many = True
    @end
    item = @py_child(item)@
    """

gen timed_body(Python language, Int milliseconds, Vector<Child> children):
    """
    milliseconds = @milliseconds@
    @container_body(language, children)@
    """

gen travels_body(Python language, StringLiteral start, StringLiteral end, Vector<Child> children):
    """
    start = @py_string(start)@
    end = @py_string(end)@
    @container_body(language, children)@
    """

gen rises_body(Python language, StringLiteral at, Int pixels, Vector<Child> children):
    """
    start = @py_string(at)@
    pixels = @pixels@
    @container_body(language, children)@
    """

gen follows_body(Python language, StringLiteral function, Vector<Child> children):
    """
    function = @py_string(function)@
    @container_body(language, children)@
    """

gen expands_body(Python language, StringLiteral at, Circle circle):
    """
    start = @py_string(at)@
    @ring_body(language, circle)@
    """
