# RUN: rlc %s --type-checked -i %stdlib

# Widgets of space hulk that the scene language has no kind for, with
# generators for the backends (ui/widget_classes.rl), which write them
# both in Python and in JavaScript.
#
# A kind is a class, and its generator an overload of widget_of that
# returns the widget of a class. These ones are made of buttons, each with
# the click that resolve_click makes from an event handler of the scene
# plus the argument the button stands for.

import ui.widget_classes

# Four buttons, one for each direction of direction.rl, that click Action
# with the arguments Args followed by the direction, as in
# DirectionPad<"Turn", GameTurn, Selected<"unit">>. Name begins the titles
# of the buttons.
cls<StringLiteral Name, Action, Args...> DirectionPad:
    Bool unused

# Six buttons that click Action with the arguments Args followed by the
# result of a die, from 1 to 6.
cls<StringLiteral Name, Action, Args...> DicePad:
    Bool unused

# The button title, which clicks action with the arguments of event
# followed by value.
fun<G, Language L, A, E> pad_button(Emitter<G, L> out, A action, E event, String title, Int value) -> Emitted:
    let click = resolve_click(out.scope, action, event, 1, 1)
    click.arguments.append(constant_argument(value))
    let clicks : Vector<ResolvedClick>
    clicks.append(click)
    return button_class(out, title, clicks, title + ": a button of a pad"s)

# left, then up over down, then right
fun<Ctx, V, G, Language L, P, StringLiteral Name, A, Args...> widget_of(DirectionPad<Name, A, Args...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let action : A
    let event : OnClick<A, Args...>
    let name = s(Name)
    let vertical : Vector<Emitted>
    vertical.append(pad_button(out, action, event, name + " up"s, 2))
    vertical.append(pad_button(out, action, event, name + " down"s, 3))
    let buttons : Vector<Emitted>
    buttons.append(pad_button(out, action, event, name + " left"s, 0))
    buttons.append(container_class(out, "Column"s, vertical, name + " up down"s, name + " up and down"s))
    buttons.append(pad_button(out, action, event, name + " right"s, 1))
    let pad = widget_class("Row"s, container_body(out.language, children_of(buttons)), snake_case(name))
    pad.caption = name
    return pad

fun<Ctx, V, G, Language L, P, StringLiteral Name, A, Args...> widget_of(DicePad<Name, A, Args...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let action : A
    let event : OnClick<A, Args...>
    let name = s(Name)
    let buttons : Vector<Emitted>
    let face = 1
    while face <= 6:
        buttons.append(pad_button(out, action, event, name + " "s + to_string(face), face))
        face = face + 1
    let pad = widget_class("Row"s, container_body(out.language, children_of(buttons)), snake_case(name))
    pad.caption = name
    return pad
