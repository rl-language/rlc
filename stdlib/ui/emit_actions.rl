# What the widgets made from actions write: buttons, and the targets of
# ActionSpots.

import ui.emittable
import ui.emit_shown
import ui.emit_parts

fun<G, Language L, V, C, P, StringLiteral Title, Handlers...> emit(Emitter<G, L> out, Button<Title, Handlers...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    return button_class(out, s(Title))

# Starts the class of a button with a title.
fun<G, Language L> button_class(Emitter<G, L> out, String title) -> Emitted:
    let made = widget_class(out, "Button", snake_case(out, title))
    add_field(out, made, "title", quoted(out, title))
    made.caption = title
    return made

fun<G, Language L, V, C, P> emit(Emitter<G, L> out, ActionTitle widget, V value, Cursor<C, P> cursor) -> Emitted:
    return caption_class(out, action_title(type_name(V), type_name(G)))

# ---- where the arguments come from

# A number of an action, with the value that the rules of `argument` give it. It
# has a button for each value when that is its own. `names` are the names of
# the values.
cls ActionNumber:
    ValueCode value
    Vector<String> names

fun<T> count_numbers(T given) -> Int:
    if is_single_number(given):
        return 1
    let count = 0
    if is_open(T):
        for name, member of given:
            count = count + count_numbers(member)
    return count

# Appends the numbers inside an argument of the action A. A rule for the
# argument gives its only number. Without one, each field has its own rule.
fun<G, Language L, A, T, C> append_action_numbers(Emitter<G, L> out, A action, T given, C path, Vector<ActionNumber> numbers):
    let source : argument(C)
    if source is OwnValue:
        if !is_single_number(given):
            if is_open(T):
                let paths : paths_type(C)
                for name, member, inner of given, paths:
                    append_action_numbers(out, action, member, inner, numbers)
                return
    if is_open(T):
        if count_numbers(given) != 1:
            error_at(out.event_location, "a rule of argument for "s + s(type_name(T)) + ", an argument of "s + s(type_name(A)) + ", gives one number but it has "s + to_string(count_numbers(given)) + ". Write a rule for each of its fields"s)
    let number : ActionNumber
    number.value = any_code(out, source)
    let titles : value_titles(C)
    for name, names of titles:
        if names is Vector<String>:
            number.names = names
    if number.names.size() == 0:
        number.names = value_range(given).names
    numbers.append(number)

fun<G, Language L, A> action_numbers(Emitter<G, L> out, A action) -> Vector<ActionNumber>:
    let paths : paths_type(Path<A>)
    let numbers : Vector<ActionNumber>
    for name, given, path of action, paths:
        append_action_numbers(out, action, given, path, numbers)
    return numbers

# Returns the click of an action with the values that its rules give.
fun<G, Language L, A> action_click(Emitter<G, L> out, A action, Vector<ActionNumber> numbers) -> ResolvedClick:
    let arguments : Vector<ValueCode>
    for number in numbers:
        arguments.append(number.value)
    return click_with(out, action, arguments, 1)

# ---- buttons

# Appends the buttons of an action: one, or one for each value of the argument
# that has its own.
fun<G, Language L, A> append_buttons(Emitter<G, L> out, A action, Vector<Emitted> widgets):
    let numbers = action_numbers(out, action)
    let click = action_click(out, action, numbers)
    let title = action_title(type_name(A), type_name(G))
    let chosen = -1
    let position = 0
    while position < numbers.size():
        if numbers.get(position).value.own:
            let which = click.paths.get(position) + " of "s + s(type_name(A))
            if chosen != -1:
                error_at(out.event_location, "ActionButtons can choose the value of one argument only, say with a rule of argument where "s + which + " comes from"s)
            let range = click.ranges.get(position)
            if !range.bounded:
                error_at(out.event_location, "say with a rule of argument where "s + which + " comes from, since its type has no list of values"s)
            if numbers.get(position).names.size() != range.high - range.low:
                error_at(out.event_location, which + " has "s + to_string(range.high - range.low) + " values, but its Titles has "s + to_string(numbers.get(position).names.size()) + " names"s)
            chosen = position
        position = position + 1
    let path : Path<A>
    let content = action_face(out, action, path)
    if chosen == -1:
        widgets.append(action_button(out, action, click, title, content, ""s))
        return
    let value = click.ranges.get(chosen).low
    for name in numbers.get(chosen).names:
        click.arguments.get(chosen) = known_code(out, to_string(value))
        let assigned = assigned_number(out, is_python(out), click.paths.get(chosen), click.ranges.get(chosen), click.booleans.get(chosen), to_string(value))
        widgets.append(action_button(out, action, click, title + " "s + name, content, assigned))
        value = value + 1

# Writes the widget that button_content gives to the button of an action, or
# nothing for one that shows its title.
fun<G, Language L, A, C> action_face(Emitter<G, L> out, A action, C path) -> Child:
    let content : button_content(C)
    let nothing : Child
    if content is ActionTitle:
        return nothing
    return emit_alone(out, content, action, source_location(button_content(C)))

gen<G, Language L> python_shown_action(Emitter<G, L> out, StringLiteral action, String assigned):
    """
    def shown_action(self, state):
        action = state.module.@class_name(out, action)@()
        @if assigned.size() != 0:
        @assigned@
        @end
        return action
    """

gen<G, Language L> javascript_shown_action(Emitter<G, L> out, StringLiteral action, String assigned):
    """
    shown_action(state) {
      const action = new state.rl.@class_name(out, action)@();
      @if assigned.size() != 0:
      @assigned@
      @end
      return action;
    }
    """

# Declares a button that shows its title, or `content`, which receives the
# action after the line `assigned`.
fun<G, Language L, A> action_button(Emitter<G, L> out, A action, ResolvedClick click, String title, Child content, String assigned) -> Emitted:
    let made = button_class(out, title)
    if content.name.size() != 0:
        made = widget_class(out, "ContentButton", snake_case(out, title))
        let children : Vector<String>
        content.attribute = "content"s
        children.append(named_child_code(out, content))
        add_field(out, made, "children", list_code(out, children))
        if is_python(out):
            add_text(out, made, python_shown_action(out, type_name(A), assigned))
        else:
            add_text(out, made, javascript_shown_action(out, type_name(A), assigned))
    let clicks : Vector<ResolvedClick>
    clicks.append(click)
    record_target(out, type_name(A), clicks)
    add_click_methods(out, made, clicks)
    return declare(out, made, camel_case(out, title) + "Button"s, "a button of "s + s(type_name(A)))

fun<G, Language L, K> add_buttons(Emitter<G, L> out, Emitted made, K widget):
    let widgets : Vector<Emitted>
    for name, action of widget:
        using ActionType = type(action)
        let first = widgets.size()
        append_buttons(out, action, widgets)
        if out.editor:
            let kind = "ActionButtons"s
            if made.base == "LegalRow":
                kind = "LegalButtons"s
            while first < widgets.size():
                let child = widgets.get(first).child
                child.name = "_action_button("s + child.name + ", "s + quoted(out, kind) + ", "s + quoted(out, type_name(ActionType)) + ", "s + quoted(out, out.scene_location) + ")"s
                widgets.get(first).child = child
                first = first + 1
    add_children(out, made, children_of(out, widgets))

fun<G, Language L, V, C, P, Actions...> emit(Emitter<G, L> out, ActionButtons<Actions...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Row", "actions")
    add_buttons(out, made, widget)
    return made

fun<G, Language L, V, C, P, Actions...> emit(Emitter<G, L> out, LegalButtons<Actions...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "LegalRow", "actions")
    add_buttons(out, made, widget)
    return made

# ---- a target for each value

# The click of the targets of an action, and the values that each of the
# arguments with a value of their own has.
cls ActionTargets:
    ResolvedClick click
    Vector<String> ranges
    Vector<String> arguments

fun<G, Language L, A> action_targets(Emitter<G, L> out, A action) -> ActionTargets:
    let numbers = action_numbers(out, action)
    let targets : ActionTargets
    targets.click = action_click(out, action, numbers)
    let position = 0
    while position < numbers.size():
        if numbers.get(position).value.own:
            let range = targets.click.ranges.get(position)
            if !range.bounded:
                error_at(out.event_location, "say with a rule of argument where "s + targets.click.paths.get(position) + " of "s + s(type_name(A)) + " comes from, since its type has no list of values"s)
            targets.click.arguments.get(position) = known_code(out, choice_code(out, targets.ranges.size()))
            let bounds = to_string(range.low) + ", "s + to_string(range.high)
            if is_python(out):
                targets.ranges.append("range("s + bounds + ")"s)
            else:
                targets.ranges.append("["s + bounds + "]"s)
        targets.arguments.append(targets.click.arguments.get(position).code)
        position = position + 1
    return targets

fun<G, Language L, A, K> spots_class(Emitter<G, L> out, A action, K widget, ActionTargets targets, String pixel) -> Emitted:
    let clicks : Vector<ResolvedClick>
    clicks.append(targets.click)
    record_target(out, type_name(A), clicks)
    let title = action_title(type_name(A), type_name(G))
    let spot = widget_class(out, "Spot", "item")
    add_field(out, spot, "content", child_code(out, emit_alone(out, widget, action, out.scene_location)))
    add_method(out, spot, "position", "state", pixel)
    add_click_methods(out, spot, clicks)
    let item = declare(out, spot, camel_case(out, title) + "Spot"s, "a legal "s + s(type_name(A))).child
    let made = widget_class(out, "Spots", "spots")
    add_field(out, made, "makes", quoted(out, class_name(out, type_name(A))))
    add_field(out, made, "values", list_code(out, targets.ranges))
    add_field(out, made, "item", item.name)
    made.caption = title
    return made

fun<G, Language L, V, C, P, A, Function X, Function Y, K> emit(Emitter<G, L> out, ActionSpots<A, X, Y, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let targets = action_targets(out, widget.action)
    let x : Call<X>
    let y : Call<Y>
    return spots_class(out, widget.action, widget.child, targets, pixel_code(out, x, y, targets.arguments))

fun<G, Language L, V, C, P, A, Function F, K> emit(Emitter<G, L> out, ActionSpotsAt<A, F, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let targets = action_targets(out, widget.action)
    let where : Call<F>
    return spots_class(out, widget.action, widget.child, targets, pixel_code(out, where, targets.arguments))
