# Checks the clicks of the events of a widget, and writes what they do.

import action
import range
import string
import diagnostics
import collections.vector
import ui.emitter
import ui.screen
import ui.ui_value

# What `Select` has, to tell it from the actions.
trait<T> SelectsValue:
    fun selection_name(T select) -> StringLiteral

# What `ActionFrom` has, to tell it from the actions.
# `returned_action` fills a target with what the function returns, and returns what the
# click does as text.
trait<T> FunctionAction:
    fun action_is_member(T action) -> Bool
    fun action_function(T action) -> StringLiteral
    fun<G, Language L> check_action_function(Emitter<G, L> out, T action, Int count)
    fun<G, A> returned_action(Screen<A> screen, G game, T action, ActionNumbers numbers, ClickTarget<A> target, String effect) -> String

# ---- the numbers of an action

# Whether a click can give T by giving each of its fields. Classes that hold
# arrays, alternatives or pointers, as String and Vector do, are not opened.
fun is_open(type T) -> Bool:
    if !is_class(T):
        return false
    for F in field_types(T):
        if is_class(F):
            if !is_open(F):
                return false
        else if !(F is Int) and !(F is Bool) and !(F is Float) and !(F is Byte):
            if !is_enumeration(F):
                return false
    return true

# Whether an argument is a single number for a click.
fun<T> is_single_number(T argument) -> Bool:
    if argument is Int:
        return true
    if argument is Bool:
        return true
    if is_enumeration(T):
        return true
    return is_bounded_number(argument)

# position_x for position.x, unless another number has that name already or the
# language does not accept it
fun<G, Language L> variable_name(Emitter<G, L> out, String path, Vector<String> taken) -> String:
    let name = ""s
    let i = 0
    while i < path.size():
        if path.get(i) == '.':
            name.append('_')
        else:
            name.append(path.get(i))
        i = i + 1
    while contains(out, taken, name) or is_taken_in_methods(out, name):
        name.append('_')
    return name

# Appends the numbers inside an argument of an action, which is one itself or a
# class made of them: position.x and position.y for a position.
fun<G, Language L, T> append_numbers(Emitter<G, L> out, T argument, String path, ResolvedClick click):
    if is_single_number(argument):
        click.fields.append(variable_name(out, path, click.fields))
        click.paths.append(path)
        click.ranges.append(value_range(argument))
        click.booleans.append(argument is Bool)
    else:
        if is_open(T):
            for name, member of argument:
                append_numbers(out, member, path + "."s + s(name), click)
        else:
            error_at(out.event_location, "UI index requires an Int, BInt, Bool or enum action argument, or a class of them, but "s + path + " is a "s + s(type_name(T)))

# ---- making a click

# Returns the click that gives the values in `event` to `action`.
fun<G, Language L, A, E> click_of(Emitter<G, L> out, A action, E event, Int button) -> ResolvedClick:
    let arguments : Vector<ValueCode>
    for name, value of event:
        arguments.append(given_code(out, value))
    return click_with(out, action, arguments, button)

# Returns the click that gives `arguments` to `action`.
fun<G, Language L, A> click_with(Emitter<G, L> out, A action, Vector<ValueCode> arguments, Int button) -> ResolvedClick:
    let click : ResolvedClick
    click.button = button
    click.name = type_name(A)
    click.arguments = arguments
    let count = arguments.size()
    if action is SelectsValue:
        if count != 1:
            error_at(out.event_location, "Select expects one argument, the value to select")
        click.select = true
        click.name = selection_name(action)
    else if action is FunctionAction:
        check_action_function(out, action, count)
        click.returned = true
        click.name = action_function(action)
        click.member = action_is_member(action)
    else if action is ApplicableTo<G>:
        for name, member of action:
            append_numbers(out, member, s(name), click)
        let expected = click.ranges.size()
        if count != expected:
            let message = s(type_name(A)) + " expects "s + to_string(expected) + " UI binding"s
            if expected != 1:
                message.append("s")
            error_at(out.event_location, message + ", received "s + to_string(count))
    else:
        error_at(out.event_location, "UI action cannot be applied to this game")
    return click

# ---- the methods of a widget

gen<G, Language L> python_click(Emitter<G, L> out, ResolvedClick click, String made):
    """
    if button == @click.button@:
        @if made.size() != 0:
        return @made@
        @end
        @if made.size() == 0:
        @for i in range(click.arguments.size()):
        @click.fields.get(i)@ = @click.arguments.get(i).code@
        @if click.arguments.get(i).optional:
        if @click.fields.get(i)@ is None:
            return None
        @end
        @if click.ranges.get(i).bounded and !click.booleans.get(i):
        if not @click.ranges.get(i).low@ <= @click.fields.get(i)@ < @click.ranges.get(i).high@:
            return None
        @end
        @end
        action = state.module.@class_name(out, click.name)@()
        @for i in range(click.arguments.size()):
        @assigned_number(out, true, click.paths.get(i), click.ranges.get(i), click.booleans.get(i), click.fields.get(i))@
        @end
        return action
        @end
    """

gen<G, Language L> javascript_click(Emitter<G, L> out, ResolvedClick click, String made):
    """
    if (button === @click.button@) {
      @if made.size() != 0:
      return @made@;
      @end
      @if made.size() == 0:
      @for i in range(click.arguments.size()):
      const @click.fields.get(i)@ = @click.arguments.get(i).code@;
      @if click.arguments.get(i).optional:
      if (@click.fields.get(i)@ === null) return null;
      @end
      @if click.ranges.get(i).bounded and !click.booleans.get(i):
      if (!(@click.ranges.get(i).low@ <= @click.fields.get(i)@ && @click.fields.get(i)@ < @click.ranges.get(i).high@)) return null;
      @end
      @end
      const action = new state.rl.@class_name(out, click.name)@();
      @for i in range(click.arguments.size()):
      @assigned_number(out, false, click.paths.get(i), click.ranges.get(i), click.booleans.get(i), click.fields.get(i))@
      @end
      return action;
      @end
    }
    """

# The line that stores a number in the action.
fun<G, Language L> assigned_number(Emitter<G, L> out, Bool python, String path, ValueRange range, Bool boolean, String code) -> String:
    let line = "action."s + member_path(out, path)
    if range.bounded and !boolean:
        line.append(".value")
    line.append(" = "s + code)
    if python:
        if boolean:
            line.append(" != 0")
        return line
    if boolean:
        line.append(" !== 0")
    return line + ";"s

# What a click does when its button is pressed. A Select click selects its
# argument. A click on a function of the game has the action that it returns,
# and one on an action builds it. The runtime applies the action when it is
# legal. An action is not legal while an argument has no value.
fun<G, Language L> click_text(Emitter<G, L> out, ResolvedClick click) -> String:
    let arguments : Vector<String>
    for value in click.arguments:
        arguments.append(value.code)
    let made = ""s
    if click.select and click.button == 0:
        made = helper_call(out, "look", quoted(out, click.name), arguments)
    if click.select and click.button != 0:
        made = helper_call(out, "select", quoted(out, click.name), arguments)
    if click.returned:
        made = result_code(out, click.name, click.member, arguments)
    if is_python(out):
        return trimmed(out, python_click(out, click, made))
    return trimmed(out, javascript_click(out, click, made))

gen<G, Language L> python_actions(Emitter<G, L> out, Vector<String> clicks):
    """
    def action(self, state, button):
        @for i in range(clicks.size()):
        @clicks.get(i)@
        @end
        return None
    """

gen<G, Language L> javascript_actions(Emitter<G, L> out, Vector<String> clicks):
    """
    action(state, button) {
      @for i in range(clicks.size()):
      @clicks.get(i)@
      @end
      return null;
    }
    """

gen<G, Language L> python_first_legal(Emitter<G, L> out, Vector<String> clicks, String calls):
    """
    @for i in range(clicks.size()):
    def click@i@(self, state, button):
        @clicks.get(i)@
        return None

    @end
    def action(self, state, button):
        return self.first_legal(state, @calls@)
    """

gen<G, Language L> javascript_first_legal(Emitter<G, L> out, Vector<String> clicks, String calls):
    """
    @for i in range(clicks.size()):
    click@i@(state, button) {
      @clicks.get(i)@
      return null;
    }

    @end
    action(state, button) {
      return this.first_legal(state, @calls@);
    }
    """

# Adds to a class the buttons it reacts to, the method that builds what a click
# does, and the one that tells whether the widget is selected, when a click
# selects it.
fun<G, Language L> add_click_methods(Emitter<G, L> out, Emitted made, Vector<ResolvedClick> clicks):
    if clicks.size() == 0:
        return
    let buttons : Vector<String>
    let texts : Vector<String>
    let calls : Vector<String>
    let alternatives = false
    for click in clicks:
        if click.alternative:
            alternatives = true
        else:
            buttons.append(to_string(click.button))
        calls.append(either(out, "self.click", "this.click") + to_string(texts.size()) + "(state, button)"s)
        texts.append(click_text(out, click))
    add_text(out, made, field_text(out, "buttons", tuple_code(out, buttons)))
    if alternatives and is_python(out):
        add_text(out, made, python_first_legal(out, texts, comma_separated(out, calls)))
    else if alternatives:
        add_text(out, made, javascript_first_legal(out, texts, comma_separated(out, calls)))
    else if is_python(out):
        add_text(out, made, python_actions(out, texts))
    else:
        add_text(out, made, javascript_actions(out, texts))
    for click in clicks:
        if click.select and click.button != 0:
            let selected = "selected(state, "s + quoted(out, click.name) + ")"s
            add_method(out, made, "is_selected", "state", selected + either(out, " == ", " === ") + click.arguments.get(0).code)
            return
