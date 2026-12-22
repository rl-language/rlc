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

gen module_text(Python language, String declared, Child root):
    """
    # The pygame interface of the game, written by stdlib/ui/python_classes.rl.
    from rlc.pygame_ui.base import *


    @declared@# the whole game
    class Scene(Root):
        child = (@root.name@, @py_string(root.access)@)


    build = Scene
    """

# ---- leaves

gen label_body(Python language, StringLiteral prefix, StringLiteral method, StringLiteral suffix):
    """
    @if s(method) != "" or s(prefix) != "" or s(suffix) != "":
    def text(self, value):
        @if s(method) == "":
        return @py_string(prefix)@ + as_text(value) + @py_string(suffix)@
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

gen titled_body(Python language, String title, Child child):
    """
    title = @py_string(title)@
    child = @py_child(child)@
    """

fun py_size(StringLiteral name, Size given, String text):
    if given is Int:
        if text.size() != 0:
            text.append(", ")
        text.append(s(name) + "="s + to_string(given))

fun py_style(Sizes sizes) -> String:
    let text = ""s
    py_size("cell_size", sizes.cell, text)
    py_size("font_size", sizes.font, text)
    py_size("gap", sizes.gap, text)
    return "dict("s + text + ")"s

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
        @if click.select:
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
        action.@click.fields.get(i)@.value = @click.fields.get(i)@
        @end
        @if click.bounds.get(i).boolean:
        action.@click.fields.get(i)@ = @click.fields.get(i)@ != 0
        @end
        @if !click.bounds.get(i).bounded and !click.bounds.get(i).boolean:
        action.@click.fields.get(i)@ = @click.fields.get(i)@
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
    let code = "call(state, "s + py_string(name)
    for argument in arguments:
        code.append(", "s + argument)
    code.append(")")
    return code

gen clicks_body(Python language, Vector<Int> buttons, Vector<String> clicks):
    """
    buttons = @py_buttons(buttons)@

    def action(self, state, button):
        @for i in range(clicks.size()):
        @clicks.get(i)@
        @end
        return None
    """
