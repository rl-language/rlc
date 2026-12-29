# Writes the interface of a game as text on a `Screen`, with what can be clicked.
#
# It follows the rules of `to_scene` and `simulation_events` as the generator does,
# but for the state that the game is in. There is a `show` for each widget that
# shows something, that changes the value, or that chooses what is inside. The
# others are only named, with what is inside of them: see `Layout`.
#
# Each line is a widget. It starts with the part of the game, and it ends with
# what a click does:
#
#     slots: Grid2D    (ui.rl:17:5)
#       [0]: Grid<3>
#         [0]: Switch > Square "X" red    target 0: GameMark {x: 0, y: 0} (not legal)
#         [1]: Switch > Square    target 1: GameMark {x: 1, y: 0}

import action
import string
import collections.vector
import ui.scene
import ui.pending_events
import ui.targets

# A widget T that can be shown for a V. `show` writes it, and returns false when
# there is nothing to see now. What it wrote is then forgotten, with its clicks.
#
# Write one for a widget of your own, beside its `emit`. Here a `Bar` shows a number
# as a bar:
#
#     fun<G, A, V, C, P, Int Max, Int Width> show(Screen<A> screen, G game, Bar<Max, Width> widget, V value, C path, P pending) -> Bool:
#         screen.line("Bar "s + value_text(value) + " of "s + to_string(Max))
#         return true
trait<V, T> Showable:
    fun<G, A, C, P> show(Screen<A> screen, G game, T widget, V value, C path, P pending) -> Bool

# A widget that shows what is inside of it, for the same value. It needs no `show`.
trait<T> Layout:
    fun is_layout(T widget)

# ---- texts

# The name of a widget with what it takes, but not the widgets inside of it:
# `Boxed<Area{padding: 8}>` for `Boxed<Area{padding: 8}, Column<...>>`.
fun widget_name(String full) -> String:
    let out : String
    let part : String
    let kept = 0
    let depth = 0
    let i = 0
    while i < full.size():
        let c = full.get(i)
        let ends = depth == 1 and (c == ',' or c == '>')
        if ends:
            if is_plain_argument(part):
                if kept != 0:
                    out.append(", ")
                else:
                    out.append("<")
                out.append(part)
                kept = kept + 1
            part = ""s
        if c == '>' or c == '}' or c == ']':
            depth = depth - 1
        if !ends and !(depth == 1 and c == ' ' and part.size() == 0):
            if depth == 0 and c != '<' and c != '>':
                out.append(c)
            else if depth != 0:
                part.append(c)
        if c == '<' or c == '{' or c == '[':
            depth = depth + 1
        i = i + 1
    if kept != 0:
        out.append(">")
    return out

fun<A, K> widget_text(Screen<A> screen, K widget) -> String:
    if screen.silent:
        return ""s
    let full = s(type_name(K))
    let i = screen.find_name(full)
    if i != -1:
        return screen.names.get(i).short
    return screen.keep_name(full, widget_name(full))

# Whether an argument of a widget is a value or a function, and not a type. The
# names of types start with a capital letter.
fun is_plain_argument(String part) -> Bool:
    if part.size() == 0:
        return false
    let first = part.get(0)
    if first < 'A' or first > 'Z':
        return true
    let i = 0
    while i < part.size():
        let c = part.get(i)
        if c == '{':
            return true
        if c == '<':
            return false
        if c == ':':
            return true
        i = i + 1
    return false

# The text of a value, as a `Label` writes it.
fun<V> value_text(V value) -> String:
    if value is String:
        return value
    if is_bounded_number(value):
        return to_string(number_in(value))
    if value is StringSerializable:
        return to_string(value)
    return s(type_name(V))

fun quoted_text(String text) -> String:
    return "\""s + text + "\""s

# The file, line and column of a rule, without the directory. It is empty for the
# rules of the library.
fun<A> rule_text(Screen<A> screen, StringLiteral location) -> String:
    if screen.silent:
        return ""s
    let full = s(location)
    let i = screen.find_name(full)
    if i != -1:
        return screen.names.get(i).short
    return screen.keep_name(full, short_location(full))

fun short_location(String full) -> String:
    let out : String
    let i = 0
    while i < full.size():
        if full.get(i) == '/' or full.get(i) == '\\':
            out = ""s
        else:
            out.append(full.get(i))
        i = i + 1
    if out.substring_matches("drawable.rl:", 0):
        return ""s
    return out

# Game.board.slots[2][0]
fun<A, P> place_text(Screen<A> screen, P path) -> String:
    if screen.silent:
        return ""s
    ref indices = screen.indices
    let out = s(type_name(type path_root(P)))
    let steps : steps_type(P)
    let index = 0
    for step of steps:
        if step is FieldStep:
            out.append("."s + s(step_name(step)))
        else:
            if index < indices.size():
                out.append("["s + to_string(indices.get(index)) + "]"s)
            index = index + 1
    return out

# The last step of a place: slots, or [2]
fun last_step(String place) -> String:
    let i = place.size() - 1
    while i > 0 and place.get(i) != '.' and place.get(i) != '[':
        i = i - 1
    if place.get(i) == '.':
        i = i + 1
    let out : String
    while i < place.size():
        out.append(place.get(i))
        i = i + 1
    return out

# ---- numbers in the values

# The number that a value is, as an `Int` or a `BInt`.
fun<T> any_number(T value) -> Int:
    if value is Int:
        return value
    if is_bounded_number(value):
        return number_in(value)
    return 0

# The number in the field that a path names.
fun<T, Q> number_at(T value, Q selector) -> Int:
    let paths : paths_type(Path<T>)
    if paths is FieldPaths<>:
        return 0
    else:
        return number_of_field(value, paths, selector)

fun<T, Paths, Q> number_of_field(T value, Paths paths, Q selector) -> Int:
    for field, path of value, paths:
        if path is Q:
            return any_number(field)
    return 0

# 120,60 for a value with the fields x and y
fun<T> pixel_text(T pixel) -> String:
    let x : T.x
    let y : T.y
    return to_string(number_at(pixel, x)) + ","s + to_string(number_at(pixel, y))

# The numbers in the fields of an element, for `Get`.
fun<T> element_numbers(T element) -> Vector<ElementNumber>:
    let numbers : Vector<ElementNumber>
    if is_class(T):
        let paths : paths_type(Path<T>)
        if paths is FieldPaths<>:
            return numbers
        else:
            append_element_numbers(element, paths, numbers)
    return numbers

fun<T, Paths> append_element_numbers(T element, Paths paths, Vector<ElementNumber> numbers):
    for field, path of element, paths:
        if field is Int or is_bounded_number(field):
            let made : ElementNumber
            made.field = field_key(path)
            made.number = any_number(field)
            numbers.append(made)

# ---- what can be clicked

# Adds a target to the screen, and to the line of its widget.
fun<A> add_target(Screen<A> screen, ClickTarget<A> target, String rule):
    target.place = screen.place
    target.rule = rule
    if screen.silent:
        screen.targets.append(target)
        return
    let text = "target "s + to_string(screen.targets.size())
    if target.button == 3:
        text.append(", right click")
    if target.button == 0:
        text.append(", mouse over")
    text.append(": ")
    text.append(target.effect)
    if !target.legal:
        text.append(" (not legal)")
    screen.add_note(text)
    screen.targets.append(target)

fun<G, A, E> add_event(Screen<A> screen, G game, E event, String rule):
    if event is Event:
        let targets : Vector<ClickTarget<A>>
        add_targets(screen, game, event, targets)
        for target in targets:
            add_target(screen, target, rule)

# A widget that has its own events, as `Button` and `WithEvents`.
trait<T> ShowsEvents:
    fun<G, A> show_own_events(Screen<A> screen, G game, T widget)

fun<G, A, StringLiteral Title, H...> show_own_events(Screen<A> screen, G game, Button<Title, H...> widget):
    let handlers : Events<H...>
    add_event(screen, game, handlers, screen.rule)

fun<G, A, K, H...> show_own_events(Screen<A> screen, G game, WithEvents<K, H...> widget):
    let handlers : Events<H...>
    add_event(screen, game, handlers, screen.rule)

# Adds what a click on a widget does: its own events, and those of the values
# around it, which wait for a widget that is `Clickable`.
fun<G, A, K, P> add_widget_targets(Screen<A> screen, G game, K widget, P pending):
    if screen.beside:
        return
    let handlers : events(K)
    add_event(screen, game, handlers, rule_text(screen, source_location(events(K))))
    if widget is ShowsEvents:
        show_own_events(screen, game, widget)
    if widget is Clickable:
        let i = screen.event_rules.size()
        for event of pending:
            i = i - 1
            add_event(screen, game, event, screen.event_rules.get(i))

# ---- traversal

# Shows the whole game to the viewer of the screen.
fun<G, A> show_game(Screen<A> screen, G game):
    screen.clear()
    let resume_index : G.resume_index
    screen.is_over = number_at(game, resume_index) == -1
    let root : Path<G>
    let nothing : Events<>
    show_value(screen, game, game, root, nothing)

# Shows a value with the widget that `to_scene` gives it.
fun<G, A, V, C, P> show_value(Screen<A> screen, G game, V value, C path, P pending) -> Bool:
    let widget : to_scene(C)
    let around = screen.rule
    screen.rule = rule_text(screen, source_location(to_scene(C)))
    screen.rule_starts = true
    let shown = show_part(screen, game, widget, value, path, pending)
    screen.rule = around
    return shown

# Shows a part of the game with some widget. The events of its rules wait for a
# widget that takes them.
fun<G, A, K, V, C, P> show_part(Screen<A> screen, G game, K widget, V value, C path, P pending) -> Bool:
    let around = screen.place
    screen.place = place_text(screen, path)
    if !screen.silent:
        screen.add_label(last_step(screen.place))
    let handlers : simulation_events(C)
    let waits = !(handlers is Events<>)
    if waits:
        screen.event_rules.append(rule_text(screen, source_location(simulation_events(C))))
    let events_now : pending_events(C, P)
    let shown = show_widget(screen, game, widget, value, path, events_now)
    if waits:
        screen.event_rules.pop()
    screen.place = around
    return shown

# Shows a widget and what a click on it does.
fun<G, A, K, V, C, P> show_widget(Screen<A> screen, G game, K widget, V value, C path, P pending) -> Bool:
    let text_size = screen.text.size()
    let targets_size = screen.targets.size()
    add_widget_targets(screen, game, widget, pending)
    let rest : child_events(K, P)
    let shown = show_inside(screen, game, widget, value, path, rest)
    if !shown:
        screen.forget_after(text_size, targets_size)
    return shown

# Shows a widget without its own clicks.
fun<G, A, K, V, C, P> show_inside(Screen<A> screen, G game, K widget, V value, C path, P pending) -> Bool:
    if widget is Showable<V>:
        return show(screen, game, widget, value, path, pending)
    if widget is Layout:
        return show_children(screen, game, widget, widget_text(screen, widget), value, path, pending)
    screen.line(widget_text(screen, widget) + " "s + value_text(value) + " (no show function)"s)
    return true

fun<K> count_children(K widget) -> Int:
    let count = 0
    for child of widget:
        if child is Drawable:
            count = count + 1
    return count

# Writes a widget as `title`, with the widgets inside of it below, or on the same
# line when there is one. Shows nothing when they all show nothing.
fun<G, A, K, V, C, P> show_children(Screen<A> screen, G game, K widget, String title, V value, C path, P pending) -> Bool:
    let count = count_children(widget)
    if count == 1:
        screen.write_around(title)
    else:
        screen.line(title)
        screen.depth = screen.depth + 1
    let shown = count == 0
    for child of widget:
        if child is Drawable:
            if show_widget(screen, game, child, value, path, pending):
                shown = true
    if count != 1:
        screen.depth = screen.depth - 1
    return shown

# Shows the child at a position of `widget`, on the same line.
fun<G, A, K, V, C, P> show_child(Screen<A> screen, G game, K widget, String title, Int wanted, V value, C path, P pending) -> Bool:
    screen.write_around(title)
    let position = 0
    for child of widget:
        if child is Drawable:
            if position == wanted:
                return show_widget(screen, game, child, value, path, pending)
            position = position + 1
    return false

# ---- texts, shapes and pictures

fun<G, A, V, C, P, Text T> show(Screen<A> screen, G game, Label<T> widget, V value, C path, P pending) -> Bool:
    screen.line("Label "s + quoted_text(s(T.prefix) + value_text(value) + s(T.suffix)))
    return true

fun<G, A, V, C, P, Int Width> show(Screen<A> screen, G game, Paragraph<Width> widget, V value, C path, P pending) -> Bool:
    screen.line(widget_text(screen, widget) + " "s + quoted_text(value_text(value)))
    return true

fun<G, A, V, C, P> show(Screen<A> screen, G game, EnumLabel widget, V value, C path, P pending) -> Bool:
    screen.line("EnumLabel "s + quoted_text(value_text(value)))
    return true

fun<G, A, V, C, P, Style S> show(Screen<A> screen, G game, Square<S> widget, V value, C path, P pending) -> Bool:
    if screen.silent:
        return true
    let text = "Square"s
    if s(S.text) != "":
        text.append(" "s + quoted_text(s(S.text)))
    let color = color_text(S.color)
    if color.size() != 0:
        text.append(" "s + color)
    screen.line(text)
    return true

# red, rgb(10, 20, 30), or nothing for the color of the theme
fun color_text(Color color) -> String:
    if color is Palette:
        if as_int(color) == 0:
            return ""s
        return any_color_text(color)
    if color is Rgb:
        return any_color_text(color)
    return ""s

# The text of a Palette, a Rgb or a Color.
fun<T> any_color_text(T color) -> String:
    if color is Palette:
        return s(color.as_string_literal())
    if color is Rgb:
        return "rgb("s + to_string(color.r) + ", "s + to_string(color.g) + ", "s + to_string(color.b) + ")"s
    if color is Color:
        return color_text(color)
    return ""s

fun<G, A, V, C, P, StringLiteral Title> show(Screen<A> screen, G game, Caption<Title> widget, V value, C path, P pending) -> Bool:
    screen.line("Caption "s + quoted_text(s(Title)))
    return true

fun<G, A, V, C, P> show(Screen<A> screen, G game, Unseen widget, V value, C path, P pending) -> Bool:
    return false

fun<G, A, V, C, P, StringLiteral Pattern, Int Width, Int Height> show(Screen<A> screen, G game, PictureOf<Pattern, Width, Height> widget, V value, C path, P pending) -> Bool:
    let pattern = s(Pattern)
    let file : String
    let i = 0
    while i < pattern.size():
        if pattern.substring_matches("{}", i):
            file.append(value_text(value))
            i = i + 2
        else:
            file.append(pattern.get(i))
            i = i + 1
    screen.line("PictureOf "s + quoted_text(file) + " "s + to_string(Width) + "x"s + to_string(Height))
    return true

fun<Circle C> is_layout(Ring<C> widget):
    return

fun<Rectangle R> is_layout(Filled<R> widget):
    return

fun<StringLiteral File, Int Width, Int Height> is_layout(Picture<File, Width, Height> widget):
    return

fun<StringLiteral Title, H...> is_layout(Button<Title, H...> widget):
    return

# ---- layout

fun<K...> is_layout(Column<K...> widget):
    return

fun<K...> is_layout(Row<K...> widget):
    return

fun<K...> is_layout(Layers<K...> widget):
    return

fun<Int Width, K...> is_layout(Wrap<Width, K...> widget):
    return

fun<K> is_layout(Framed<K> widget):
    return

fun<K> is_layout(Unmarked<K> widget):
    return

fun<K> is_layout(InputBlocking<K> widget):
    return

fun<Sizes S, K> is_layout(WithSizes<S, K> widget):
    return

fun<Buttons B, K> is_layout(WithButtons<B, K> widget):
    return

fun<Area A, K> is_layout(Boxed<A, K> widget):
    return

fun<Int Percent, K> is_layout(Scaled<Percent, K> widget):
    return

fun<View S, K> is_layout(Viewport<S, K> widget):
    return

fun<Action, Function F> is_layout(Animation<Action, F> widget):
    return

fun<Int Milliseconds, K> is_layout(Lasts<Milliseconds, K> widget):
    return

fun<Int Milliseconds, K> is_layout(Delayed<Milliseconds, K> widget):
    return

fun<Start, End, K> is_layout(Travels<Start, End, K> widget):
    return

fun<At, Int Pixels, K> is_layout(Rises<At, Pixels, K> widget):
    return

fun<Function F, K> is_layout(Follows<F, K> widget):
    return

fun<At, Circle C> is_layout(Expands<At, C> widget):
    return

# The title is there also when nothing is after it.
fun<G, A, V, C, P, StringLiteral Title, K> show(Screen<A> screen, G game, Titled<Title, K> widget, V value, C path, P pending) -> Bool:
    return show_titled(screen, game, s(Title), widget.child, value, path, pending)

fun<G, A, K, V, C, P> show_titled(Screen<A> screen, G game, String title, K child, V value, C path, P pending) -> Bool:
    let label = screen.label
    let around = screen.around
    let note = screen.note
    let text = "Titled "s + quoted_text(title)
    screen.write_around(text)
    if !show_widget(screen, game, child, value, path, pending):
        screen.label = label
        screen.around = around
        screen.note = note
        screen.line(text)
    return true

# What is beside the mouse when it rests on the first widget comes after it.
fun<G, A, V, C, P, K, Tip> show(Screen<A> screen, G game, WithTooltip<K, Tip> widget, V value, C path, P pending) -> Bool:
    screen.line("WithTooltip"s)
    screen.depth = screen.depth + 1
    let shown = show_widget(screen, game, widget.child, value, path, pending)
    let beside = screen.beside
    screen.beside = true
    screen.write_around("beside the mouse"s)
    let nothing : Events<>
    show_widget(screen, game, widget.tip, value, path, nothing)
    screen.beside = beside
    screen.depth = screen.depth - 1
    return shown

# It is there while the mouse is over something that selects a value under the
# same name.
fun<G, A, V, C, P, StringLiteral Name, K> show(Screen<A> screen, G game, Tooltip<Name, K> widget, V value, C path, P pending) -> Bool:
    let given = screen.selected(s(Name))
    if !given.known:
        return false
    let beside = screen.beside
    screen.beside = true
    let shown = show_children(screen, game, widget, widget_text(screen, widget), value, path, pending)
    screen.beside = beside
    return shown

fun<G, A, V, C, P, K, H...> show(Screen<A> screen, G game, WithEvents<K, H...> widget, V value, C path, P pending) -> Bool:
    return show_inside(screen, game, widget.child, value, path, pending)

fun<G, A, V, C, P, K> show(Screen<A> screen, G game, Stacked<K> widget, V value, C path, P pending) -> Bool:
    return show_inside(screen, game, widget.child, value, path, pending)

fun<G, A, V, C, P, K> show(Screen<A> screen, G game, Centered<K> widget, V value, C path, P pending) -> Bool:
    return show_inside(screen, game, widget.child, value, path, pending)

fun<G, A, V, C, P, Int Milliseconds, K> show(Screen<A> screen, G game, Glides<Milliseconds, K> widget, V value, C path, P pending) -> Bool:
    return show_inside(screen, game, widget.child, value, path, pending)

fun<G, A, V, C, P, K> show(Screen<A> screen, G game, EveryIndex<K> widget, V value, C path, P pending) -> Bool:
    screen.every_index = true
    return show_inside(screen, game, widget.child, value, path, pending)

# ---- what a function returns, and what one player sees

fun<G, A, V, C, P, Function F, K, Rest...> show(Screen<A> screen, G game, When<F, K, Rest...> widget, V value, C path, P pending) -> Bool:
    let function : Signature<F>
    let holds = false
    call_about(function, game, value, screen.viewer, holds)
    return show_child(screen, game, widget, widget_text(screen, widget) + " "s + yes_or_no(holds), 1 - int(holds), value, path, pending)

fun yes_or_no(Bool holds) -> String:
    if holds:
        return "yes"s
    return "no"s

fun<G, A, V, C, P, K...> show(Screen<A> screen, G game, Switch<K...> widget, V value, C path, P pending) -> Bool:
    let chosen = 0
    if value is Bool:
        chosen = int(value)
    else if value is Enum:
        chosen = value.as_int()
    else:
        chosen = any_number(value) - value_range(value).low
    return show_child(screen, game, widget, "Switch"s, chosen, value, path, pending)

fun<G, A, V, C, P> show(Screen<A> screen, G game, CurrentValue widget, V value, C path, P pending) -> Bool:
    let options : held_types(V)
    let shown = false
    for option of options:
        if show_held(screen, game, value, option, pending):
            shown = true
    return shown

# Shows the value if it is a T, which is the type of `option`.
fun<G, A, V, T, P> show_held(Screen<A> screen, G game, V value, T option, P pending) -> Bool:
    if value is T:
        let held : Path<T>
        screen.write_around("CurrentValue"s)
        return show_value(screen, game, value, held, pending)
    return false

fun<G, A, V, C, P, K, Rest...> show(Screen<A> screen, G game, OwnerOnly<K, Rest...> widget, V value, C path, P pending) -> Bool:
    let field : V.owner
    let owner = number_at(value, field)
    let sees = owner == -1 or screen.viewer == -2 or screen.viewer == owner
    return show_child(screen, game, widget, "OwnerOnly of player "s + to_string(owner), 1 - int(sees), value, path, pending)

fun<G, A, V, C, P, Function F, K> show(Screen<A> screen, G game, Computed<F, K> widget, V value, C path, P pending) -> Bool:
    let function : Signature<F>
    let result : function_result(F)
    if !call_about(function, game, value, screen.viewer, result):
        return false
    let detached : Path<function_result(F)>
    return show_children(screen, game, widget, widget_text(screen, widget), result, detached, pending)

fun<G, A, V, C, P, Function F, K, Args...> show(Screen<A> screen, G game, ComputedFor<F, K, Args...> widget, V value, C path, P pending) -> Bool:
    let numbers : Vector<Int>
    for argument of widget:
        if argument is UIValue:
            let given = value_now(screen, game, argument)
            if !given.known:
                return false
            numbers.append(given.number)
    let function : Signature<F>
    let result : function_result(F)
    if !call_with_game(function, game, numbers, screen.viewer, result):
        return false
    let detached : Path<function_result(F)>
    return show_children(screen, game, widget, widget_text(screen, widget), result, detached, pending)

# The circle is there also when nothing is inside of it.
fun<G, A, V, C, P, Function F, Circle Drawn, K> show(Screen<A> screen, G game, Disc<F, Drawn, K> widget, V value, C path, P pending) -> Bool:
    let function : Signature<F>
    let radius : Int
    if !call_about(function, game, value, screen.viewer, radius):
        return false
    screen.line(widget_text(screen, widget) + " radius "s + to_string(radius))
    screen.depth = screen.depth + 1
    show_widget(screen, game, widget.child, value, path, pending)
    screen.depth = screen.depth - 1
    return true

fun<G, A, V, C, P, Function F, K> show(Screen<A> screen, G game, Tinted<F, K> widget, V value, C path, P pending) -> Bool:
    let function : Signature<F>
    let color : function_result(F)
    if !call_about(function, game, value, screen.viewer, color):
        return false
    return show_children(screen, game, widget, "Tinted "s + any_color_text(color), value, path, pending)

fun<T> append_corners(String text, T corners):
    if corners is Listed:
        let i = 0
        while i < element_count(corners):
            text.append(" "s + pixel_of_element(corners, i))
            i = i + 1

fun<G, A, V, C, P, Function F, Stroke S> show(Screen<A> screen, G game, Polygon<F, S> widget, V value, C path, P pending) -> Bool:
    let function : Signature<F>
    let corners : function_result(F)
    if !call_about(function, game, value, screen.viewer, corners):
        return false
    let text = widget_text(screen, widget)
    append_corners(text, corners)
    screen.line(text)
    return true

# ---- fields

fun<G, A, V, C, P, Q, K...> show(Screen<A> screen, G game, Field<Q, K...> widget, V value, C path, P pending) -> Bool:
    let paths : paths_type(C)
    let local : paths_type(Path<V>)
    for field, full, relative of value, paths, local:
        if relative is Q:
            return show_element(screen, game, widget, field, full, pending)
    return false

# Shows a part of a value, with the widget given in `widget` if there is one,
# otherwise with that of its type.
fun<G, A, K, T, C, P> show_element(Screen<A> screen, G game, K widget, T element, C path, P pending) -> Bool:
    for child of widget:
        if child is Drawable:
            return show_part(screen, game, child, element, path, pending)
    return show_value(screen, game, element, path, pending)

# Shows a field after its name.
fun<G, A, T, C, P> show_named(Screen<A> screen, G game, String name, T field, C path, P pending):
    let text = "Titled "s + quoted_text(name + ": "s)
    screen.write_around(text)
    if !show_value(screen, game, field, path, pending):
        screen.line(text)

fun<G, A, V, C, P, K...> show(Screen<A> screen, G game, Fields<K...> widget, V value, C path, P pending) -> Bool:
    let paths : paths_type(C)
    let local : paths_type(Path<V>)
    screen.line("Fields"s)
    screen.depth = screen.depth + 1
    for name, field, full, relative of value, paths, local:
        if !(relative is V.resume_index):
            show_named(screen, game, s(name), field, full, pending)
    screen.depth = screen.depth - 1
    return true

fun<G, A, V, C, P> show(Screen<A> screen, G game, Unnamed widget, V value, C path, P pending) -> Bool:
    let paths : paths_type(C)
    let local : paths_type(Path<V>)
    let alone = shown_field_count(type V) == 1
    if !alone:
        screen.line("Unnamed"s)
        screen.depth = screen.depth + 1
    let shown = !alone
    for field, full, relative of value, paths, local:
        if !(relative is V.resume_index):
            if show_value(screen, game, field, full, pending):
                shown = true
    if !alone:
        screen.depth = screen.depth - 1
    return shown

fun<G, A, V, C, P, Paths...> show(Screen<A> screen, G game, NamedFields<Paths...> widget, V value, C path, P pending) -> Bool:
    screen.line("NamedFields"s)
    screen.depth = screen.depth + 1
    for selector of widget:
        show_selected(screen, game, selector, value, path, pending)
    screen.depth = screen.depth - 1
    return true

fun<G, A, Q, V, C, P> show_selected(Screen<A> screen, G game, Q selector, V value, C path, P pending):
    let paths : paths_type(C)
    let local : paths_type(Path<V>)
    for name, field, full, relative of value, paths, local:
        if relative is Q:
            show_named(screen, game, s(name), field, full, pending)

# ---- collections

# Shows the element at a position of a collection.
fun<G, A, K, T, C, P> show_item(Screen<A> screen, G game, K widget, T element, Int position, C path, P pending) -> Bool:
    screen.indices.append(position)
    screen.elements.append(element_numbers(element))
    let item : indexed_path(C)
    let shown = show_element(screen, game, widget, element, item, pending)
    screen.elements.pop()
    screen.indices.pop()
    return shown

# Shows the elements of a collection below the line of its widget. It shows
# nothing when all of them do, but an empty one is there.
fun<G, A, K, Listed V, C, P> show_items(Screen<A> screen, G game, K widget, String title, V value, Int count, C path, P pending) -> Bool:
    screen.line(title)
    screen.depth = screen.depth + 1
    let shown = count == 0
    let equal_items : EqualItems
    let i = 0
    while i < count:
        let lines = screen.lines
        let text_start = screen.text.size()
        let targets_start = screen.targets.size()
        if show_at(screen, game, widget, value, i, path, pending):
            shown = true
        if !screen.silent:
            equal_items.add(screen, i, lines, text_start, targets_start)
        i = i + 1
    equal_items.finish(screen, screen.targets.size())
    screen.depth = screen.depth - 1
    return shown

# An array or a list, which `show` goes through in the same way: it shows the
# element at a position, and reads the numbers in its fields.
trait<T> Listed:
    fun element_count(T collection) -> Int
    fun<G, A, K, C, P> show_at(Screen<A> screen, G game, K widget, T collection, Int position, C path, P pending) -> Bool
    fun<Q> number_of_element(T collection, Int position, Q selector) -> Int
    fun pixel_of_element(T collection, Int position) -> String

fun<T, Int N> element_count(T[N] collection) -> Int:
    return N

fun<T, Int N, G, A, K, C, P> show_at(Screen<A> screen, G game, K widget, T[N] collection, Int position, C path, P pending) -> Bool:
    return show_item(screen, game, widget, collection[position], position, path, pending)

fun<T, Int N, Q> number_of_element(T[N] collection, Int position, Q selector) -> Int:
    return number_at(collection[position], selector)

fun<T, Int N> pixel_of_element(T[N] collection, Int position) -> String:
    return pixel_text(collection[position])

fun<T> element_count(Vector<T> collection) -> Int:
    return collection.size()

fun<T, G, A, K, C, P> show_at(Screen<A> screen, G game, K widget, Vector<T> collection, Int position, C path, P pending) -> Bool:
    return show_item(screen, game, widget, collection.get(position), position, path, pending)

fun<T, Q> number_of_element(Vector<T> collection, Int position, Q selector) -> Int:
    return number_at(collection.get(position), selector)

fun<T> pixel_of_element(Vector<T> collection, Int position) -> String:
    return pixel_text(collection.get(position))

fun<T, Int N> element_count(BoundedVector<T, N> collection) -> Int:
    return collection.size()

fun<T, Int N, G, A, K, C, P> show_at(Screen<A> screen, G game, K widget, BoundedVector<T, N> collection, Int position, C path, P pending) -> Bool:
    return show_item(screen, game, widget, collection.get(position), position, path, pending)

fun<T, Int N, Q> number_of_element(BoundedVector<T, N> collection, Int position, Q selector) -> Int:
    return number_at(collection.get(position), selector)

fun<T, Int N> pixel_of_element(BoundedVector<T, N> collection, Int position) -> String:
    return pixel_text(collection.get(position))

fun<G, A, T, Int N, C, P, Int Columns, K...> show(Screen<A> screen, G game, Grid<Columns, K...> widget, T[N] value, C path, P pending) -> Bool:
    return show_items(screen, game, widget, widget_text(screen, widget), value, N, path, pending)

fun<G, A, T, Int Columns, Int Rows, C, P> show(Screen<A> screen, G game, Grid2D widget, T[Columns][Rows] value, C path, P pending) -> Bool:
    return show_items(screen, game, matrix_layout(value), "Grid2D"s, value, Rows, path, pending)

fun<G, A, Listed V, C, P, K...> show(Screen<A> screen, G game, List<K...> widget, V value, C path, P pending) -> Bool:
    return show_items(screen, game, widget, "List"s, value, element_count(value), path, pending)

fun<G, A, Listed V, C, P, X, Y, K...> show(Screen<A> screen, G game, Scatter<X, Y, K...> widget, V value, C path, P pending) -> Bool:
    let x : X
    let y : Y
    screen.line("Scatter"s)
    screen.depth = screen.depth + 1
    let count = element_count(value)
    let shown = count == 0
    let i = 0
    while i < count:
        screen.add_note("at column "s + to_string(number_of_element(value, i, x)) + ", row "s + to_string(number_of_element(value, i, y)))
        if show_at(screen, game, widget, value, i, path, pending):
            shown = true
        i = i + 1
    screen.depth = screen.depth - 1
    return shown

# ---- elements at the pixels that functions of the game give

# A widget that puts things at pixels. `pixel_now` writes the pixel for some
# numbers in `pixel`. It returns false when there is none.
trait<T> GivesPixels:
    fun<G> pixel_now(T widget, G game, Vector<Int> numbers, Int viewer, String pixel) -> Bool

fun<G, Function X, Function Y> pixel_of_two(Signature<X> across, Signature<Y> down, G game, Vector<Int> numbers, Int viewer, String pixel) -> Bool:
    let x = 0
    let y = 0
    if !call_with_game(across, game, numbers, viewer, x):
        return false
    if !call_with_game(down, game, numbers, viewer, y):
        return false
    pixel = to_string(x) + ","s + to_string(y)
    return true

fun<G, Function F> pixel_of_one(Signature<F> where, G game, Vector<Int> numbers, Int viewer, String pixel) -> Bool:
    let result : function_result(F)
    if !call_with_game(where, game, numbers, viewer, result):
        return false
    pixel = pixel_text(result)
    return true

fun<G, Function X, Function Y, K...> pixel_now(Placed<X, Y, K...> widget, G game, Vector<Int> numbers, Int viewer, String pixel) -> Bool:
    let across : Signature<X>
    let down : Signature<Y>
    return pixel_of_two(across, down, game, numbers, viewer, pixel)

fun<G, Function F, K...> pixel_now(PlacedAt<F, K...> widget, G game, Vector<Int> numbers, Int viewer, String pixel) -> Bool:
    let where : Signature<F>
    return pixel_of_one(where, game, numbers, viewer, pixel)

fun<G, Action, Function X, Function Y, K> pixel_now(ActionSpots<Action, X, Y, K> widget, G game, Vector<Int> numbers, Int viewer, String pixel) -> Bool:
    let across : Signature<X>
    let down : Signature<Y>
    return pixel_of_two(across, down, game, numbers, viewer, pixel)

fun<G, Action, Function F, K> pixel_now(ActionSpotsAt<Action, F, K> widget, G game, Vector<Int> numbers, Int viewer, String pixel) -> Bool:
    let where : Signature<F>
    return pixel_of_one(where, game, numbers, viewer, pixel)

# An element is not there while it has no pixel.
fun<G, A, GivesPixels K, Listed V, C, P> show_placed(Screen<A> screen, G game, K widget, V value, C path, P pending) -> Bool:
    let numbers : Vector<Int>
    if screen.every_index:
        numbers = screen.indices
    screen.every_index = false
    screen.line(widget_text(screen, widget))
    screen.depth = screen.depth + 1
    let count = element_count(value)
    let placed = 0
    let shown = false
    let i = 0
    while i < count:
        let given = numbers
        given.append(i)
        let pixel : String
        if pixel_now(widget, game, given, screen.viewer, pixel):
            placed = placed + 1
            screen.add_note("at "s + pixel)
            if show_at(screen, game, widget, value, i, path, pending):
                shown = true
        i = i + 1
    screen.depth = screen.depth - 1
    return shown or placed == 0

fun<G, A, Listed V, C, P, Function X, Function Y, K...> show(Screen<A> screen, G game, Placed<X, Y, K...> widget, V value, C path, P pending) -> Bool:
    return show_placed(screen, game, widget, value, path, pending)

fun<G, A, Listed V, C, P, Function F, K...> show(Screen<A> screen, G game, PlacedAt<F, K...> widget, V value, C path, P pending) -> Bool:
    return show_placed(screen, game, widget, value, path, pending)

# ---- buttons and spots of the actions

# A number of an action, as the rules of `argument` give it. When it is its own,
# it goes from `low` to `high`, excluded.
cls ActionArgument:
    GivenNumber given
    Int low
    Int high
    Vector<String> names

# Appends the numbers inside an argument of an action. A rule for the argument
# gives its only number. Without one, each field has its own rule.
fun<G, A, T, C> append_arguments(Screen<A> screen, G game, T argument, C path, Vector<ActionArgument> arguments):
    let source : argument(C)
    if source is OwnValue:
        if !is_single_number(argument):
            if is_open(T):
                let paths : paths_type(C)
                append_all_arguments(screen, game, argument, paths, arguments)
                return
    let made : ActionArgument
    made.given = any_value_now(screen, game, source)
    let range = value_range(argument)
    made.low = range.low
    made.high = range.high
    let titles : value_titles(C)
    for names of titles:
        if names is Vector<String>:
            made.names = names
    if made.names.size() == 0:
        made.names = range.names
    arguments.append(made)

fun<G, A, T, Paths> append_all_arguments(Screen<A> screen, G game, T fields, Paths paths, Vector<ActionArgument> arguments):
    if paths is FieldPaths<>:
        return
    else:
        append_each_argument(screen, game, fields, paths, arguments)

fun<G, A, T, Paths> append_each_argument(Screen<A> screen, G game, T fields, Paths paths, Vector<ActionArgument> arguments):
    for argument, path of fields, paths:
        append_arguments(screen, game, argument, path, arguments)

fun<G, A, M> arguments_of(Screen<A> screen, G game, M action) -> Vector<ActionArgument>:
    let paths : paths_type(Path<M>)
    let arguments : Vector<ActionArgument>
    append_all_arguments(screen, game, action, paths, arguments)
    return arguments

fun given_numbers(Vector<ActionArgument> arguments) -> Vector<GivenNumber>:
    let numbers : Vector<GivenNumber>
    for argument in arguments:
        numbers.append(argument.given)
    return numbers

# Gives to the arguments that have their own value the smallest one. Returns
# false when there is none.
fun first_choice(Vector<ActionArgument> arguments, Vector<GivenNumber> numbers) -> Bool:
    let i = 0
    while i < arguments.size():
        if arguments.get(i).given.own:
            if arguments.get(i).low >= arguments.get(i).high:
                return false
            numbers.get(i) = known_number(arguments.get(i).low)
        i = i + 1
    return true

# Goes to the next choice of the arguments that have their own value, changing the
# last ones first. Returns false after the last choice.
fun next_choice(Vector<ActionArgument> arguments, Vector<GivenNumber> numbers) -> Bool:
    let i = arguments.size() - 1
    while i >= 0:
        ref argument = arguments.get(i)
        if argument.given.own:
            ref number = numbers.get(i)
            number.number = number.number + 1
            if number.number < argument.high:
                return true
            number.number = argument.low
        i = i - 1
    return false

# A button for an action, or one for each value of the argument that has its own.
# With `only_legal`, the others are not there. Returns whether there is one.
fun<G, A, M> show_buttons(Screen<A> screen, G game, M action, Bool only_legal) -> Bool:
    let arguments = arguments_of(screen, game, action)
    let numbers = given_numbers(arguments)
    if !first_choice(arguments, numbers):
        return false
    let shown = false
    let more = true
    while more:
        let title = action_title(type_name(M), type_name(G))
        let own : Vector<Int>
        let i = 0
        while i < arguments.size():
            if arguments.get(i).given.own:
                title.append(" "s + arguments.get(i).names.get(numbers.get(i).number - arguments.get(i).low))
                own.append(numbers.get(i).number)
            else:
                own.append(0)
            i = i + 1
        let target = target_with(screen, game, action, numbers, 1)
        if target.legal or !only_legal:
            shown = true
            if !screen.beside:
                add_target(screen, target, screen.rule)
            show_button(screen, game, action, own, title)
        more = next_choice(arguments, numbers)
    return shown

# What a button shows: its title, or what `button_content` gives to the action.
fun<G, A, M> show_button(Screen<A> screen, G game, M action, Vector<Int> own, String title):
    let path : Path<M>
    let content : button_content(Path<M>)
    if content is ActionTitle:
        screen.line("Button "s + quoted_text(title))
        return
    let shown = action
    let position = 0
    for field of shown:
        take_numbers(field, own, position)
    screen.line("Button"s)
    screen.depth = screen.depth + 1
    let nothing : Events<>
    show_widget(screen, game, content, shown, path, nothing)
    screen.depth = screen.depth - 1

fun<G, A, V, C, P> show(Screen<A> screen, G game, ActionTitle widget, V value, C path, P pending) -> Bool:
    screen.line("Caption "s + quoted_text(action_title(type_name(V), type_name(G))))
    return true

fun<G, A, V, C, P, Actions...> show(Screen<A> screen, G game, ActionButtons<Actions...> widget, V value, C path, P pending) -> Bool:
    screen.line("ActionButtons"s)
    screen.depth = screen.depth + 1
    for action of widget:
        show_buttons(screen, game, action, false)
    screen.depth = screen.depth - 1
    return true

fun<G, A, V, C, P, Actions...> show(Screen<A> screen, G game, LegalButtons<Actions...> widget, V value, C path, P pending) -> Bool:
    screen.line("LegalButtons"s)
    screen.depth = screen.depth + 1
    let shown = false
    for action of widget:
        if show_buttons(screen, game, action, true):
            shown = true
    screen.depth = screen.depth - 1
    return shown

# A spot for each legal choice of the arguments that have their own value.
fun<G, A, GivesPixels K, M, D> show_spots(Screen<A> screen, G game, K widget, M action, D content):
    screen.line(widget_text(screen, widget))
    if screen.is_over:
        return
    screen.depth = screen.depth + 1
    let arguments = arguments_of(screen, game, action)
    let numbers = given_numbers(arguments)
    let more = first_choice(arguments, numbers)
    while more:
        let target = target_with(screen, game, action, numbers, 1)
        if target.legal:
            let plain : Vector<Int>
            for number in numbers:
                plain.append(number.number)
            let pixel : String
            if pixel_now(widget, game, plain, screen.viewer, pixel):
                let text_size = screen.text.size()
                let targets_size = screen.targets.size()
                let shown = action
                let position = 0
                for field of shown:
                    take_numbers(field, plain, position)
                screen.add_note("at "s + pixel)
                if !screen.beside:
                    add_target(screen, target, screen.rule)
                let path : Path<M>
                let nothing : Events<>
                screen.write_around("Spot"s)
                if !show_widget(screen, game, content, shown, path, nothing):
                    screen.forget_after(text_size, targets_size)
        more = next_choice(arguments, numbers)
    screen.depth = screen.depth - 1

fun<G, A, V, C, P, M, Function X, Function Y, K> show(Screen<A> screen, G game, ActionSpots<M, X, Y, K> widget, V value, C path, P pending) -> Bool:
    show_spots(screen, game, widget, widget.action, widget.child)
    return true

fun<G, A, V, C, P, M, Function F, K> show(Screen<A> screen, G game, ActionSpotsAt<M, F, K> widget, V value, C path, P pending) -> Bool:
    show_spots(screen, game, widget, widget.action, widget.child)
    return true
