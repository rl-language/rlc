# Shows a game on a `Screen`: what is there, where it is, and what can be clicked.
#
# It follows the rules of `to_scene` and `simulation_events` for the state that the
# game is in. There is a `show` for each widget. Everything that a widget draws is in its
# box, whose size `show` gives. The box of a widget is inside of the box of the one that
# contains it:
#
#     walk 1: show the widgets inside, then choose the size of this one
#     walk 2: give a place in the window to each box, from the outermost
#
# Changing the container rearranges the same child boxes.
#
# | Before | After |
# | --- | --- |
# | ![show before](../../imgs/ui/reference/show_before.png) | ![show after](../../imgs/ui/reference/show_after.png) |
#
# The text of a `Screen` has a line for each widget, with its place, its size, and
# what a click does:
#
#     slots: Grid2D  8,34 204x204    (ui.rl:17:5)
#       [0]: Grid<3>  8,34 204x64
#         [0]: Switch > Square "X" red  8,34 64x64  target 0: GameMark {x: 0, y: 0} (not legal)
#         [1]: Switch > Square  78,34 64x64  target 1: GameMark {x: 1, y: 0}
#
# Legal targets gain a green outline. Occupied cells stay unmarked.
#
# | Before | After |
# | --- | --- |
# | ![show before](../../imgs/ui/reference/show2_before.png) | ![show after](../../imgs/ui/reference/show2_after.png) |

import action
import string
import collections.vector
import ui.scene
import ui.pending_events
import ui.targets

# A widget T that can be shown for a V. `show` gives a size to its box, and returns false
# when there is nothing to see now. The box is then forgotten, with what is inside.
#
# Write one for a widget of your own, beside its `emit`. Here a `Bar` shows a number
# as a bar. `describe` says what one sees, for the text of the screen. Without it, that
# is the name of the widget.
#
#     fun<G, A, V, C, P, Int Max, Int Width> show(Screen<A> screen, G game, Bar<Max, Width> widget, V value, C path, P pending) -> Bool:
#         screen.size(Width, 12)
#         screen.describe("Bar "s + value_text(value) + " of "s + to_string(Max))
#         return true
#
# A bar with a value of seven out of ten, illustrated with two rectangles.
#
# | Before | After |
# | --- | --- |
# | ![Showable before](../../imgs/ui/reference/Showable_before.png) | ![Showable after](../../imgs/ui/reference/Showable_after.png) |
trait<V, T> Showable:
    fun<G, A, C, P> show(Screen<A> screen, G game, T widget, V value, C path, P pending) -> Bool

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

# What a widget is, for the text of the screen.
fun<A, K> widget_text(Screen<A> screen, K widget) -> String:
    return short_widget_name(screen, type_name(K))

# Writes it as what the current widget is.
@never_inline
fun<A> describe_widget(Screen<A> screen, StringLiteral name):
    screen.describe(short_widget_name(screen, name))

# Not part of widget_text, which is compiled for each type of widget.
fun<A> short_widget_name(Screen<A> screen, StringLiteral name) -> String:
    if !screen.described:
        return ""s
    let full = s(name)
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

# How many characters `value_text` returns. It makes no copy of a `String`.
fun<V> value_length(V value) -> Int:
    if value is String:
        return character_count(value)
    return character_count(value_text(value))

fun quoted_text(String text) -> String:
    return "\""s + text + "\""s

# The file, line and column of a rule, without the directory. It is empty for the
# rules of the library.
fun<A> rule_text(Screen<A> screen, StringLiteral location) -> String:
    if !screen.described:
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

# Labels the next box with the last step of a path: slots, or [2]
fun<A, P> label_step(Screen<A> screen, P path):
    let steps : steps_type(P)
    let name = type_name(type path_root(P))
    let before = 0
    let count = 0
    for step of steps:
        if step is FieldStep:
            name = step_name(step)
            before = count
        else:
            count = count + 1
    label_index_or_name(screen, name, before, count)

# Not part of label_step, which is compiled for each path.
@never_inline
fun<A> label_index_or_name(Screen<A> screen, StringLiteral name, Int before, Int count):
    screen.next.label = index_or_name(screen, name, before, count)

# The last of the first `count` indices, or `name` when only those `before` it are
# known.
fun<A> index_or_name(Screen<A> screen, StringLiteral name, Int before, Int count) -> String:
    let known = min(count, screen.indices.size())
    if known > before:
        return "["s + to_string(screen.indices.get(known - 1)) + "]"s
    return last_step(s(name))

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
    if is_class(T):
        let wanted = only_field_of(selector)
        for name, field of value:
            if same_text(name, wanted):
                return any_number(field)
    return 0

# Keeps the numbers in the fields of an element, for `Get`. `depth` says which of the
# lists around the widget has it.
fun<A, T> add_element_numbers(Screen<A> screen, T element, Int depth):
    if is_class(T):
        let paths : paths_type(Path<T>)
        if paths is FieldPaths<>:
            return
        else:
            append_element_numbers(screen, element, paths, depth)

fun<A, T, Paths> append_element_numbers(Screen<A> screen, T element, Paths paths, Int depth):
    for field, path of element, paths:
        if field is Int or is_bounded_number(field):
            let made : ElementNumber
            made.depth = depth
            made.field = path_key(path)
            made.number = any_number(field)
            screen.elements.append(made)

fun<P> path_key(P path) -> StringLiteral:
    return type_name(P)

# ---- what can be clicked

# Adds what a click on the current widget does for an event. `rule` says where it is
# written.
fun<G, A, E> add_event(Screen<A> screen, G game, E event, String rule):
    if event is Event:
        let i = screen.targets.size()
        add_targets(screen, game, event)
        if screen.described:
            while i < screen.targets.size():
                screen.target_rules.get(i) = rule
                i = i + 1

# A widget that has its own events, as `Button` and `WithEvents`.
trait<T> ShowsEvents:
    fun<G, A> show_own_events(Screen<A> screen, G game, T widget)

fun<G, A, StringLiteral Title, H...> show_own_events(Screen<A> screen, G game, Button<Title, H...> widget):
    let handlers : Events<H...>
    add_own_event(screen, game, handlers)

fun<G, A, K, H...> show_own_events(Screen<A> screen, G game, WithEvents<K, H...> widget):
    let handlers : Events<H...>
    add_own_event(screen, game, handlers)

# The rule of the widget is on its line already.
fun<G, A, E> add_own_event(Screen<A> screen, G game, E event):
    if event is Event:
        add_targets(screen, game, event)

# Adds what a click on a widget does: its own events, and those of the values
# around it, which wait for a widget that is `Clickable`.
fun<G, A, K, P> add_widget_targets(Screen<A> screen, G game, K widget, P pending):
    if screen.beside:
        return
    let handlers : events(K)
    if !(handlers is Events<>):
        add_event(screen, game, handlers, rule_text(screen, source_location(events(K))))
    if widget is ShowsEvents:
        show_own_events(screen, game, widget)
    if widget is Clickable:
        if screen.described:
            let i = screen.event_rules.size()
            for event of pending:
                i = i - 1
                add_event(screen, game, event, screen.event_rules.get(i))
        else:
            for event of pending:
                add_own_event(screen, game, event)

# ---- traversal

# Shows the whole game to the viewer of the screen, and finds where everything is.
fun<G, A> show_game(Screen<A> screen, G game):
    screen.clear()
    let resume_index : G.resume_index
    screen.is_over = number_at(game, resume_index) == -1
    let root : Path<G>
    let nothing : Events<>
    show_value(screen, game, game, root, nothing)
    screen.boxes.place_all(screen.boxes.look.padding)

# Shows a value with the widget that `to_scene` gives it.
fun<G, A, V, C, P> show_value(Screen<A> screen, G game, V value, C path, P pending) -> Bool:
    let widget : value_widget(V, C)
    if !screen.described:
        return show_part(screen, game, widget, value, path, pending)
    screen.next.rule = rule_text(screen, source_location(to_scene(C)))
    return show_part(screen, game, widget, value, path, pending)

# Shows a part of the game with some widget. The events of its rules wait for a
# widget that takes them.
fun<G, A, K, V, C, P> show_part(Screen<A> screen, G game, K widget, V value, C path, P pending) -> Bool:
    let events_now : pending_events(C, P)
    if !screen.described:
        return show_widget(screen, game, widget, value, path, events_now)
    label_step(screen, path)
    let handlers : simulation_events(C)
    let waits = !(handlers is Events<>)
    if waits:
        screen.event_rules.append(rule_text(screen, source_location(simulation_events(C))))
    let shown = show_widget(screen, game, widget, value, path, events_now)
    if waits:
        screen.event_rules.drop_back(1)
    return shown

# Shows a widget in a box of its own, with what a click on it does.
fun<G, A, K, V, C, P> show_widget(Screen<A> screen, G game, K widget, V value, C path, P pending) -> Bool:
    let before = screen.mark()
    let around = screen.boxes.current
    let position = screen.open_box()
    if screen.beside:
        screen.boxes.put_beside()
    add_widget_targets(screen, game, widget, pending)
    let rest : child_events(K, P)
    let shown = show_inside(screen, game, widget, value, path, rest)
    screen.close_box(position, around, shown, before)
    return shown

# Shows a widget in the box that is open, without its own clicks.
fun<G, A, K, V, C, P> show_inside(Screen<A> screen, G game, K widget, V value, C path, P pending) -> Bool:
    if screen.described:
        describe_widget(screen, type_name(K))
    if widget is Showable<V>:
        return show(screen, game, widget, value, path, pending)
    else:
        if screen.described:
            screen.describe(widget_text(screen, widget) + " "s + value_text(value) + " (no show function)"s)
        let shown = show_children(screen, game, widget, value, path, pending)
        screen.boxes.lay_over()
        return shown

# Shows the widgets inside of a widget, for the same value. Returns false when none of
# them shows anything.
fun<G, A, K, V, C, P> show_children(Screen<A> screen, G game, K widget, V value, C path, P pending) -> Bool:
    let shown = false
    let count = 0
    for child of widget:
        if child is Drawable:
            count = count + 1
            if show_widget(screen, game, child, value, path, pending):
                shown = true
    return shown or count == 0

# Shows them on top of each other, which also makes a widget with a single one inside as
# large as that one.
fun<G, A, K, V, C, P> show_over(Screen<A> screen, G game, K widget, V value, C path, P pending) -> Bool:
    let shown = show_children(screen, game, widget, value, path, pending)
    screen.boxes.lay_over()
    return shown

# Shows only the one of them at a position.
fun<G, A, K, V, C, P> show_child(Screen<A> screen, G game, K widget, Int wanted, V value, C path, P pending) -> Bool:
    let position = 0
    let shown = false
    for child of widget:
        if child is Drawable:
            if position == wanted:
                shown = show_widget(screen, game, child, value, path, pending)
            position = position + 1
    screen.boxes.lay_over()
    return shown

# The size that a rule gives, or the usual one.
fun given_size(Size given, Int usual) -> Int:
    if given is Int:
        return given
    return usual

# ---- texts, shapes and pictures

fun<G, A, V, C, P, Text T> show(Screen<A> screen, G game, Label<T> widget, V value, C path, P pending) -> Bool:
    screen.boxes.size_text(character_count(T.prefix) + value_length(value) + character_count(T.suffix))
    if screen.described:
        screen.describe("Label "s + quoted_text(s(T.prefix) + value_text(value) + s(T.suffix)))
    return true

# Gives to the box the size of a text, which is on one line.
fun<A> show_text(Screen<A> screen, StringLiteral widget, String text):
    screen.boxes.size_text(character_count(text))
    if screen.described:
        screen.describe(s(widget) + " "s + quoted_text(text))

fun<G, A, V, C, P, Int Width> show(Screen<A> screen, G game, Paragraph<Width> widget, V value, C path, P pending) -> Bool:
    if value is String:
        size_paragraph(screen.boxes, value, Width)
    else:
        size_paragraph(screen.boxes, value_text(value), Width)
    if screen.described:
        screen.describe(widget_text(screen, widget) + " "s + quoted_text(value_text(value)))
    return true

# Gives to the current box the size of a text that continues on the next line after
# `width` pixels. It is only cut between two words.
fun size_paragraph(ScreenLayout boxes, String text, Int width):
    let widest = 0
    let lines = 0
    # the characters of the line, and of the word that comes after them
    let line = 0
    let word = 0
    let i = 0
    while i <= text.size():
        let ends_line = i == text.size()
        if !ends_line:
            ends_line = text.get(i) == '\n'
        if ends_line or text.get(i) == ' ':
            if word != 0:
                if line == 0:
                    line = word
                else if text_width(boxes.look, line + 1 + word) > width:
                    widest = max(widest, line)
                    lines = lines + 1
                    line = word
                else:
                    line = line + 1 + word
                word = 0
            if ends_line:
                widest = max(widest, line)
                lines = lines + 1
                line = 0
        else if starts_character(text.get(i)):
            word = word + 1
        i = i + 1
    boxes.size(text_width(boxes.look, widest), lines * text_height(boxes.look))

fun<G, A, V, C, P> show(Screen<A> screen, G game, EnumLabel widget, V value, C path, P pending) -> Bool:
    show_text(screen, "EnumLabel", value_text(value))
    return true

fun<G, A, V, C, P, Style S> show(Screen<A> screen, G game, Square<S> widget, V value, C path, P pending) -> Bool:
    let side = screen.boxes.look.square
    screen.size(side, side)
    if screen.described:
        let text = "Square"s
        if s(S.text) != "":
            text.append(" "s + quoted_text(s(S.text)))
        let color = color_text(S.color)
        if color.size() != 0:
            text.append(" "s + color)
        screen.describe(text)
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
    screen.boxes.size_text(character_count(Title))
    if screen.described:
        screen.describe("Caption "s + quoted_text(s(Title)))
    return true

fun<G, A, V, C, P> show(Screen<A> screen, G game, Unseen widget, V value, C path, P pending) -> Bool:
    return false

fun<G, A, V, C, P, StringLiteral Pattern, Int Width, Int Height> show(Screen<A> screen, G game, PictureOf<Pattern, Width, Height> widget, V value, C path, P pending) -> Bool:
    screen.size(Width, Height)
    if screen.described:
        screen.describe("PictureOf "s + quoted_text(picture_name(s(Pattern), value_text(value))))
    return true

# The name of the file of a `PictureOf`: the pattern with the value in place of {}.
fun picture_name(String pattern, String value) -> String:
    let file : String
    let i = 0
    while i < pattern.size():
        if pattern.substring_matches("{}", i):
            file.append(value)
            i = i + 2
        else:
            file.append(pattern.get(i))
            i = i + 1
    return file

fun<G, A, V, C, P, StringLiteral File, Int Width, Int Height> show(Screen<A> screen, G game, Picture<File, Width, Height> widget, V value, C path, P pending) -> Bool:
    screen.size(Width, Height)
    return true

fun<G, A, V, C, P, Circle Drawn> show(Screen<A> screen, G game, Ring<Drawn> widget, V value, C path, P pending) -> Bool:
    screen.size(2 * Drawn.radius, 2 * Drawn.radius)
    return true

fun<G, A, V, C, P, Rectangle R> show(Screen<A> screen, G game, Filled<R> widget, V value, C path, P pending) -> Bool:
    screen.size(R.width, R.height)
    return true

fun<G, A, V, C, P, StringLiteral Title, H...> show(Screen<A> screen, G game, Button<Title, H...> widget, V value, C path, P pending) -> Bool:
    screen.boxes.size_text(character_count(Title))
    screen.boxes.pad(screen.boxes.look.padding, 0, 0)
    return true

# ---- layout

fun<G, A, V, C, P, K...> show(Screen<A> screen, G game, Column<K...> widget, V value, C path, P pending) -> Bool:
    let shown = show_children(screen, game, widget, value, path, pending)
    screen.boxes.lay_in_line(1)
    return shown

fun<G, A, V, C, P, K...> show(Screen<A> screen, G game, Row<K...> widget, V value, C path, P pending) -> Bool:
    let shown = show_children(screen, game, widget, value, path, pending)
    let flows = true
    for child of widget:
        if !(child is ShowsEvents):
            flows = false
    screen.boxes.now().flows = flows and !(widget is ShowsEvents)
    screen.boxes.lay_in_line(0)
    return shown

fun<G, A, V, C, P, Int Width, K...> show(Screen<A> screen, G game, Wrap<Width, K...> widget, V value, C path, P pending) -> Bool:
    show_children(screen, game, widget, value, path, pending)
    screen.boxes.lay_in_lines(Width)
    return screen.boxes.has_children()

fun<G, A, V, C, P, K...> show(Screen<A> screen, G game, Layers<K...> widget, V value, C path, P pending) -> Bool:
    return show_over(screen, game, widget, value, path, pending)

fun<G, A, V, C, P, K> show(Screen<A> screen, G game, Unmarked<K> widget, V value, C path, P pending) -> Bool:
    return show_over(screen, game, widget, value, path, pending)

fun<G, A, V, C, P, K> show(Screen<A> screen, G game, InputBlocking<K> widget, V value, C path, P pending) -> Bool:
    screen.boxes.blockers.append(screen.boxes.current)
    return show_over(screen, game, widget, value, path, pending)

fun<G, A, V, C, P, K> show(Screen<A> screen, G game, Framed<K> widget, V value, C path, P pending) -> Bool:
    let shown = show_over(screen, game, widget, value, path, pending)
    screen.boxes.pad(screen.boxes.look.padding, 0, 0)
    screen.boxes.now().centers = true
    return shown

fun<G, A, V, C, P, Area Drawn, K> show(Screen<A> screen, G game, Boxed<Drawn, K> widget, V value, C path, P pending) -> Bool:
    let shown = show_over(screen, game, widget, value, path, pending)
    screen.boxes.pad(Drawn.padding, Drawn.width, Drawn.height)
    screen.boxes.now().centers = Drawn.centered
    return shown or widget.child is Unseen

fun<G, A, V, C, P, Sizes S, K> show(Screen<A> screen, G game, WithSizes<S, K> widget, V value, C path, P pending) -> Bool:
    let look = screen.boxes.look
    let sizes = S
    screen.boxes.look.square = given_size(sizes.square, look.square)
    screen.boxes.look.font = given_size(sizes.font, look.font)
    screen.boxes.look.gap = given_size(sizes.gap, look.gap)
    let shown = show_over(screen, game, widget, value, path, pending)
    screen.boxes.look = look
    return shown

fun<G, A, V, C, P, Buttons B, K> show(Screen<A> screen, G game, WithButtons<B, K> widget, V value, C path, P pending) -> Bool:
    let look = screen.boxes.look
    let buttons = B
    screen.boxes.look.padding = given_size(buttons.padding, look.padding)
    let shown = show_over(screen, game, widget, value, path, pending)
    screen.boxes.look = look
    return shown

# The place of what is inside of a `Scaled` or a `Viewport` is counted in its own
# pixels, from its corner.
fun<G, A, V, C, P, Int Percent, K> show(Screen<A> screen, G game, Scaled<Percent, K> widget, V value, C path, P pending) -> Bool:
    let shown = show_over(screen, game, widget, value, path, pending)
    ref box = screen.boxes.now()
    box.percent = Percent
    box.width = ((box.width * Percent) + 99) / 100
    box.height = ((box.height * Percent) + 99) / 100
    return shown

fun<G, A, V, C, P, View Window, K> show(Screen<A> screen, G game, Viewport<Window, K> widget, V value, C path, P pending) -> Bool:
    let shown = show_over(screen, game, widget, value, path, pending)
    screen.boxes.now().percent = -1
    screen.size(Window.width, Window.height)
    return shown

# The title is there also when nothing is after it.
fun<G, A, V, C, P, StringLiteral Title, K> show(Screen<A> screen, G game, Titled<Title, K> widget, V value, C path, P pending) -> Bool:
    add_title(screen, s(Title))
    show_widget(screen, game, widget.child, value, path, pending)
    screen.boxes.lay_in_line(0)
    return true

# Opens and closes the box of the text before a widget.
fun<A> add_title(Screen<A> screen, String title):
    if screen.described:
        screen.describe("Titled "s + quoted_text(title))
        screen.words.append(screen.next)
    screen.boxes.add_text(title)

# What is beside the mouse when it rests on the first widget comes after it.
fun<G, A, V, C, P, K, Tip> show(Screen<A> screen, G game, WithTooltip<K, Tip> widget, V value, C path, P pending) -> Bool:
    screen.list_children()
    let shown = show_widget(screen, game, widget.child, value, path, pending)
    screen.boxes.lay_over()
    if screen.described:
        screen.next.label = "beside the mouse"s
    let beside = screen.beside
    screen.beside = true
    let nothing : Events<>
    show_widget(screen, game, widget.tip, value, path, nothing)
    screen.beside = beside
    screen.start_words()
    return shown

# It is there while the mouse is over something that selects a value under the
# same name, and takes no room.
fun<G, A, V, C, P, StringLiteral Name, K> show(Screen<A> screen, G game, Tooltip<Name, K> widget, V value, C path, P pending) -> Bool:
    let given = screen.selected(Name)
    if !given.known:
        return false
    let beside = screen.beside
    screen.beside = true
    screen.boxes.put_beside()
    let shown = show_over(screen, game, widget, value, path, pending)
    screen.beside = beside
    return shown

fun<G, A, V, C, P, K, H...> show(Screen<A> screen, G game, WithEvents<K, H...> widget, V value, C path, P pending) -> Bool:
    return show_inside(screen, game, widget.child, value, path, pending)

fun<G, A, V, C, P, K> show(Screen<A> screen, G game, Stacked<K> widget, V value, C path, P pending) -> Bool:
    screen.stacked = true
    return show_inside(screen, game, widget.child, value, path, pending)

fun<G, A, V, C, P, K> show(Screen<A> screen, G game, Centered<K> widget, V value, C path, P pending) -> Bool:
    let shown = show_inside(screen, game, widget.child, value, path, pending)
    screen.boxes.center_line()
    return shown

fun<G, A, V, C, P, Int Milliseconds, K> show(Screen<A> screen, G game, Glides<Milliseconds, K> widget, V value, C path, P pending) -> Bool:
    return show_inside(screen, game, widget.child, value, path, pending)

fun<G, A, V, C, P, K> show(Screen<A> screen, G game, EveryIndex<K> widget, V value, C path, P pending) -> Bool:
    screen.every_index = true
    return show_inside(screen, game, widget.child, value, path, pending)

# ---- animations, which take no room

# Nothing plays until the action is made.
fun<G, A, V, C, P, Action, Function F> show(Screen<A> screen, G game, Animation<Action, F> widget, V value, C path, P pending) -> Bool:
    return true

fun<G, A, V, C, P, Int Milliseconds, K> show(Screen<A> screen, G game, Lasts<Milliseconds, K> widget, V value, C path, P pending) -> Bool:
    return show_over(screen, game, widget, value, path, pending)

fun<G, A, V, C, P, Int Milliseconds, K> show(Screen<A> screen, G game, Delayed<Milliseconds, K> widget, V value, C path, P pending) -> Bool:
    return show_over(screen, game, widget, value, path, pending)

fun<G, A, V, C, P, Start, End, K> show(Screen<A> screen, G game, Travels<Start, End, K> widget, V value, C path, P pending) -> Bool:
    return show_moving(screen, game, widget, value, path, pending)

fun<G, A, V, C, P, At, Int Pixels, K> show(Screen<A> screen, G game, Rises<At, Pixels, K> widget, V value, C path, P pending) -> Bool:
    return show_moving(screen, game, widget, value, path, pending)

fun<G, A, V, C, P, Function F, K> show(Screen<A> screen, G game, Follows<F, K> widget, V value, C path, P pending) -> Bool:
    return show_moving(screen, game, widget, value, path, pending)

fun<G, A, V, C, P, At, Circle Drawn> show(Screen<A> screen, G game, Expands<At, Drawn> widget, V value, C path, P pending) -> Bool:
    return true

fun<G, A, K, V, C, P> show_moving(Screen<A> screen, G game, K widget, V value, C path, P pending) -> Bool:
    let shown = show_children(screen, game, widget, value, path, pending)
    screen.size(0, 0)
    return shown

# ---- what a function returns, and what one player sees

fun<G, A, V, C, P, Function F, K, Rest...> show(Screen<A> screen, G game, When<F, K, Rest...> widget, V value, C path, P pending) -> Bool:
    let function : Signature<F>
    let holds = false
    call_about(function, game, value, screen.viewer, holds)
    if screen.described:
        screen.describe(widget_text(screen, widget) + " "s + yes_or_no(holds))
    return show_child(screen, game, widget, 1 - int(holds), value, path, pending)

fun yes_or_no(Bool holds) -> String:
    if holds:
        return "yes"s
    return "no"s

fun<G, A, V, C, P, K...> show(Screen<A> screen, G game, Switch<K...> widget, V value, C path, P pending) -> Bool:
    if screen.described:
        screen.describe("Switch"s)
    let chosen = 0
    if value is Bool:
        chosen = int(value)
    else if value is Enum:
        chosen = value.as_int()
    else:
        chosen = any_number(value) - value_bounds(value).low
    return show_child(screen, game, widget, chosen, value, path, pending)

fun<G, A, V, C, P> show(Screen<A> screen, G game, CurrentValue widget, V value, C path, P pending) -> Bool:
    let options : held_types(V)
    let shown = false
    for option of options:
        if show_held(screen, game, value, option, pending):
            shown = true
    screen.boxes.lay_over()
    return shown

# Shows the value if it is a T, which is the type of `option`.
fun<G, A, V, T, P> show_held(Screen<A> screen, G game, V value, T option, P pending) -> Bool:
    if value is T:
        let held : Path<T>
        return show_value(screen, game, value, held, pending)
    return false

fun<G, A, V, C, P, K, Rest...> show(Screen<A> screen, G game, OwnerOnly<K, Rest...> widget, V value, C path, P pending) -> Bool:
    let field : V.owner
    let owner = number_at(value, field)
    let sees = owner == -1 or screen.viewer == -2 or screen.viewer == owner
    if screen.described:
        screen.describe("OwnerOnly of player "s + to_string(owner))
    return show_child(screen, game, widget, 1 - int(sees), value, path, pending)

fun<G, A, V, C, P, Function F, K> show(Screen<A> screen, G game, Computed<F, K> widget, V value, C path, P pending) -> Bool:
    let function : Signature<F>
    let result : function_result(F)
    if !call_about(function, game, value, screen.viewer, result):
        return false
    let detached : Path<function_result(F)>
    return show_over(screen, game, widget, result, detached, pending)

fun<G, A, V, C, P, Function F, K, Args...> show(Screen<A> screen, G game, ComputedFor<F, K, Args...> widget, V value, C path, P pending) -> Bool:
    let numbers : ActionNumbers
    let known = true
    screen.reads_selection = false
    for argument of widget:
        if argument is UIValue:
            let given = value_now(screen, game, argument)
            known = known and given.known
            numbers.append(given.number)
    if screen.reads_selection and !screen.beside:
        # with something else selected, other things to click may be inside
        screen.depends_on_selection = screen.depends_on_selection or can_have_targets(K)
    if !known:
        return false
    let function : Signature<F>
    let result : function_result(F)
    if !call_with_game(function, game, numbers, screen.viewer, result):
        return false
    let detached : Path<function_result(F)>
    return show_over(screen, game, widget, result, detached, pending)

# Whether there may be something to click in a widget. Those that only show a text or a
# picture have nothing.
fun can_have_targets(type K) -> Bool:
    return !(K is Unclickable)

# A widget where nothing can be clicked, whatever the rules say.
trait<T> Unclickable:
    fun is_unclickable(T widget)

fun<Text T> is_unclickable(Label<T> widget):
    return

fun<Int Width> is_unclickable(Paragraph<Width> widget):
    return

fun is_unclickable(EnumLabel widget):
    return

# The circle is there also when nothing is inside of it.
fun<G, A, V, C, P, Function F, Circle Drawn, K> show(Screen<A> screen, G game, Disc<F, Drawn, K> widget, V value, C path, P pending) -> Bool:
    let function : Signature<F>
    let radius : Int
    if !call_about(function, game, value, screen.viewer, radius):
        return false
    show_children(screen, game, widget, value, path, pending)
    screen.size(2 * radius, 2 * radius)
    screen.boxes.now().centers = true
    return true

fun<G, A, V, C, P, Function F, K> show(Screen<A> screen, G game, Tinted<F, K> widget, V value, C path, P pending) -> Bool:
    let function : Signature<F>
    let color : function_result(F)
    if !call_about(function, game, value, screen.viewer, color):
        return false
    if screen.described:
        screen.describe("Tinted "s + any_color_text(color))
    return show_over(screen, game, widget, value, path, pending)

# The corners are written after the name. The shape takes no room.
fun<G, A, V, C, P, Function F, Stroke S> show(Screen<A> screen, G game, Polygon<F, S> widget, V value, C path, P pending) -> Bool:
    let function : Signature<F>
    let corners : function_result(F)
    if !call_about(function, game, value, screen.viewer, corners):
        return false
    if screen.described:
        let text = widget_text(screen, widget)
        if corners is Listed:
            let i = 0
            while i < element_count(corners):
                let x = 0
                let y = 0
                pixel_of_element(corners, i, x, y)
                text.append(" "s + to_string(x) + ","s + to_string(y))
                i = i + 1
        screen.describe(text)
    return true

# ---- fields

fun<G, A, V, C, P, Q, K...> show(Screen<A> screen, G game, Field<Q, K...> widget, V value, C path, P pending) -> Bool:
    if screen.described:
        screen.describe(""s)
    let paths : paths_type(C)
    let local : paths_type(Path<V>)
    let shown = false
    for field, full, relative of value, paths, local:
        if relative is Q:
            shown = show_element(screen, game, widget, field, full, pending)
    screen.boxes.now().is_field = true
    screen.boxes.lay_over()
    return shown

# Shows a part of a value, with the widget given in `widget` if there is one,
# otherwise with that of its type.
fun<G, A, K, T, C, P> show_element(Screen<A> screen, G game, K widget, T element, C path, P pending) -> Bool:
    for child of widget:
        if child is Drawable:
            return show_part(screen, game, child, element, path, pending)
    return show_value(screen, game, element, path, pending)

# Shows a field after its name, in a box of its own.
fun<G, A, T, C, P> show_named(Screen<A> screen, G game, String name, T field, C path, P pending):
    if untitled_scalar(type T, type C):
        show_value(screen, game, field, path, pending)
        return
    let before = screen.mark()
    let around = screen.boxes.current
    let position = screen.open_box()
    if screen.beside:
        screen.boxes.put_beside()
    add_title(screen, name + ": "s)
    show_value(screen, game, field, path, pending)
    screen.boxes.lay_in_line(0)
    screen.close_box(position, around, true, before)

fun<G, A, V, C, P, K...> show(Screen<A> screen, G game, Fields<K...> widget, V value, C path, P pending) -> Bool:
    let paths : paths_type(C)
    let local : paths_type(Path<V>)
    screen.list_children()
    for name, field, full, relative of value, paths, local:
        if !(relative is V.resume_index):
            show_named(screen, game, s(name), field, full, pending)
    screen.boxes.lay_in_line(1)
    return true

fun<G, A, V, C, P> show(Screen<A> screen, G game, Unnamed widget, V value, C path, P pending) -> Bool:
    let paths : paths_type(C)
    let local : paths_type(Path<V>)
    if shown_field_count(type V) == 1:
        if screen.described:
            screen.describe(""s)
    for field, full, relative of value, paths, local:
        if !(relative is V.resume_index):
            show_value(screen, game, field, full, pending)
    screen.boxes.lay_in_line(1)
    return screen.boxes.has_children()

fun<G, A, V, C, P, Paths...> show(Screen<A> screen, G game, NamedFields<Paths...> widget, V value, C path, P pending) -> Bool:
    if screen.described:
        screen.describe("NamedFields"s)
        screen.list_children()
    for selector of widget:
        show_selected(screen, game, selector, value, path, pending)
    screen.boxes.lay_in_line(1)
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
    let depth = screen.indices.size()
    let numbers = screen.elements.size()
    let box = screen.boxes.list.size()
    screen.indices.append(position)
    add_element_numbers(screen, element, depth)
    let item : indexed_path(C)
    let shown = show_element(screen, game, widget, element, item, pending)
    screen.elements.drop_back(screen.elements.size() - numbers)
    screen.indices.drop_back(1)
    if shown:
        screen.boxes.list.get(box).number = position
    return shown

# Shows the elements of a collection. It shows nothing when all of them do, but an
# empty one is there.
fun<G, A, K, Listed V, C, P> show_items(Screen<A> screen, G game, K widget, V value, Int count, C path, P pending) -> Bool:
    let i = 0
    while i < count:
        show_at(screen, game, widget, value, i, path, pending)
        i = i + 1
    return count == 0 or screen.boxes.has_children()

# An array or a list, which `show` goes through in the same way: it shows the
# element at a position, and reads the numbers in its fields.
trait<T> Listed:
    fun element_count(T collection) -> Int
    fun<G, A, K, C, P> show_at(Screen<A> screen, G game, K widget, T collection, Int position, C path, P pending) -> Bool
    fun<Q> number_of_element(T collection, Int position, Q selector) -> Int
    fun pixel_of_element(T collection, Int position, Int x, Int y)

fun<T, Int N> element_count(T[N] collection) -> Int:
    return N

fun<T, Int N, G, A, K, C, P> show_at(Screen<A> screen, G game, K widget, T[N] collection, Int position, C path, P pending) -> Bool:
    return show_item(screen, game, widget, collection[position], position, path, pending)

fun<T, Int N, Q> number_of_element(T[N] collection, Int position, Q selector) -> Int:
    return number_at(collection[position], selector)

fun<T, Int N> pixel_of_element(T[N] collection, Int position, Int x, Int y):
    read_pixel(collection[position], x, y)

fun<T> element_count(Vector<T> collection) -> Int:
    return collection.size()

fun<T, G, A, K, C, P> show_at(Screen<A> screen, G game, K widget, Vector<T> collection, Int position, C path, P pending) -> Bool:
    return show_item(screen, game, widget, collection.get(position), position, path, pending)

fun<T, Q> number_of_element(Vector<T> collection, Int position, Q selector) -> Int:
    return number_at(collection.get(position), selector)

fun<T> pixel_of_element(Vector<T> collection, Int position, Int x, Int y):
    read_pixel(collection.get(position), x, y)

fun<T, Int N> element_count(BoundedVector<T, N> collection) -> Int:
    return collection.size()

fun<T, Int N, G, A, K, C, P> show_at(Screen<A> screen, G game, K widget, BoundedVector<T, N> collection, Int position, C path, P pending) -> Bool:
    return show_item(screen, game, widget, collection.get(position), position, path, pending)

fun<T, Int N, Q> number_of_element(BoundedVector<T, N> collection, Int position, Q selector) -> Int:
    return number_at(collection.get(position), selector)

fun<T, Int N> pixel_of_element(BoundedVector<T, N> collection, Int position, Int x, Int y):
    read_pixel(collection.get(position), x, y)

# Reads the pixel in a value with the fields x and y.
fun<T> read_pixel(T pixel, Int x, Int y):
    let across : T.x
    let down : T.y
    x = number_at(pixel, across)
    y = number_at(pixel, down)

fun<G, A, T, Int N, C, P, Int Columns, K...> show(Screen<A> screen, G game, Grid<Columns, K...> widget, T[N] value, C path, P pending) -> Bool:
    let shown = show_items(screen, game, widget, value, N, path, pending)
    screen.boxes.lay_in_grid(Columns, N)
    return shown

fun<G, A, T, Int Columns, Int Rows, C, P> show(Screen<A> screen, G game, Grid2D widget, T[Columns][Rows] value, C path, P pending) -> Bool:
    let shown = show_items(screen, game, matrix_layout(value), value, Rows, path, pending)
    screen.boxes.lay_in_grid(1, Rows)
    return shown

fun<G, A, Listed V, C, P, K...> show(Screen<A> screen, G game, List<K...> widget, V value, C path, P pending) -> Bool:
    if screen.described:
        screen.describe("List"s)
    let shown = show_items(screen, game, widget, value, element_count(value), path, pending)
    screen.boxes.now().flows = !(widget is ShowsEvents)
    screen.boxes.lay_in_line(1)
    return shown

# The elements are over the squares of a board, and take no room.
fun<G, A, Listed V, C, P, X, Y, K...> show(Screen<A> screen, G game, Scatter<X, Y, K...> widget, V value, C path, P pending) -> Bool:
    if screen.described:
        screen.describe("Scatter"s)
    let column : X
    let row : Y
    let count = element_count(value)
    let i = 0
    while i < count:
        let position = screen.boxes.list.size()
        if show_at(screen, game, widget, value, i, path, pending):
            screen.boxes.list.get(position).x = number_of_element(value, i, column)
            screen.boxes.list.get(position).y = number_of_element(value, i, row)
        i = i + 1
    let look = screen.boxes.look
    screen.boxes.lay_on_squares(look.square, look.square + look.gap)
    screen.size(0, 0)
    return count == 0 or screen.boxes.has_children()

# ---- elements at the pixels that functions of the game give

# A widget that puts things at pixels. `pixel_now` writes the pixel for some numbers in
# `x` and `y`. It returns false when there is none.
trait<T> GivesPixels:
    fun<G> pixel_now(T widget, G game, ActionNumbers numbers, Int viewer, Int x, Int y) -> Bool

fun<G, Function X, Function Y> pixel_of_two(Signature<X> across, Signature<Y> down, G game, ActionNumbers numbers, Int viewer, Int x, Int y) -> Bool:
    if !call_with_game(across, game, numbers, viewer, x):
        return false
    return call_with_game(down, game, numbers, viewer, y)

fun<G, Function F> pixel_of_one(Signature<F> where, G game, ActionNumbers numbers, Int viewer, Int x, Int y) -> Bool:
    let result : function_result(F)
    if !call_with_game(where, game, numbers, viewer, result):
        return false
    read_pixel(result, x, y)
    return true

fun<G, Function X, Function Y, K...> pixel_now(Placed<X, Y, K...> widget, G game, ActionNumbers numbers, Int viewer, Int x, Int y) -> Bool:
    let across : Signature<X>
    let down : Signature<Y>
    return pixel_of_two(across, down, game, numbers, viewer, x, y)

fun<G, Function F, K...> pixel_now(PlacedAt<F, K...> widget, G game, ActionNumbers numbers, Int viewer, Int x, Int y) -> Bool:
    let where : Signature<F>
    return pixel_of_one(where, game, numbers, viewer, x, y)

fun<G, Action, Function X, Function Y, K> pixel_now(ActionSpots<Action, X, Y, K> widget, G game, ActionNumbers numbers, Int viewer, Int x, Int y) -> Bool:
    let across : Signature<X>
    let down : Signature<Y>
    return pixel_of_two(across, down, game, numbers, viewer, x, y)

fun<G, Action, Function F, K> pixel_now(ActionSpotsAt<Action, F, K> widget, G game, ActionNumbers numbers, Int viewer, Int x, Int y) -> Bool:
    let where : Signature<F>
    return pixel_of_one(where, game, numbers, viewer, x, y)

# An element is not there while it has no pixel.
fun<G, A, GivesPixels K, Listed V, C, P> show_placed(Screen<A> screen, G game, K widget, V value, C path, P pending) -> Bool:
    let numbers : ActionNumbers
    if screen.every_index:
        for index in screen.indices:
            numbers.append(index)
    let stacked = screen.stacked
    screen.every_index = false
    screen.stacked = false
    screen.list_children()
    let count = element_count(value)
    let placed = 0
    let i = 0
    while i < count:
        let given = numbers
        given.append(i)
        let x = 0
        let y = 0
        if pixel_now(widget, game, given, screen.viewer, x, y):
            placed = placed + 1
            let position = screen.boxes.list.size()
            if show_at(screen, game, widget, value, i, path, pending):
                screen.boxes.list.get(position).x = x
                screen.boxes.list.get(position).y = y
        i = i + 1
    screen.boxes.lay_at_pixels(stacked)
    screen.size(0, 0)
    return placed == 0 or screen.boxes.has_children()

fun<G, A, Listed V, C, P, Function X, Function Y, K...> show(Screen<A> screen, G game, Placed<X, Y, K...> widget, V value, C path, P pending) -> Bool:
    return show_placed(screen, game, widget, value, path, pending)

fun<G, A, Listed V, C, P, Function F, K...> show(Screen<A> screen, G game, PlacedAt<F, K...> widget, V value, C path, P pending) -> Bool:
    return show_placed(screen, game, widget, value, path, pending)

# ---- buttons and spots of the actions

# A number of an action, as the rules of `argument` give it. When it is its own,
# it goes from `low` to `high`, excluded.
cls ActionArgument:
    GivenNumber given
    # for what is selected, its name
    Bool is_selected
    StringLiteral selection
    # whether something selected changes it in another way
    Bool depends
    Int low
    Int high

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
    screen.reads_selection = false
    made.given = any_value_now(screen, game, source)
    if source is NamesSelection:
        made.is_selected = true
        made.selection = selected_name(source)
    else:
        made.depends = screen.reads_selection
    let bounds = value_bounds(argument)
    made.low = bounds.low
    made.high = bounds.high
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

fun given_numbers(Vector<ActionArgument> arguments) -> GivenNumbers:
    let numbers : GivenNumbers
    for argument in arguments:
        numbers.append(argument.given)
        if argument.is_selected:
            numbers.add_selection(argument.selection)
        numbers.depends = numbers.depends or argument.depends
    return numbers

# Gives to the arguments that have their own value the smallest one. Returns
# false when there is none.
fun first_choice(Vector<ActionArgument> arguments, GivenNumbers given) -> Bool:
    given.unknown = false
    let i = 0
    while i < arguments.size():
        ref argument = arguments.get(i)
        if argument.given.own:
            if argument.low >= argument.high:
                return false
            given.numbers.values[i] = argument.low
        else if !argument.given.known:
            given.unknown = true
        i = i + 1
    return true

# Goes to the next choice of the arguments that have their own value, changing the
# last ones first. Returns false after the last choice.
fun next_choice(Vector<ActionArgument> arguments, GivenNumbers given) -> Bool:
    let i = arguments.size() - 1
    while i >= 0:
        ref argument = arguments.get(i)
        if argument.given.own:
            given.numbers.values[i] = given.numbers.values[i] + 1
            if given.numbers.values[i] < argument.high:
                return true
            given.numbers.values[i] = argument.low
        i = i - 1
    return false

# A button for an action, or one for each value of the argument that has its own.
# With `only_legal`, the others are not there.
fun<G, A, M> show_buttons(Screen<A> screen, G game, M action, Bool only_legal):
    let arguments = arguments_of(screen, game, action)
    let given = given_numbers(arguments)
    if !screen.beside and !screen.can_skip(action):
        add_after_selecting(screen, game, action, given, -1, 1)
    let more = first_choice(arguments, given)
    while more:
        let before = screen.mark()
        let around = screen.boxes.current
        let position = screen.open_box()
        if screen.beside:
            screen.boxes.put_beside()
        let is_legal = add_legal_click(screen, game, action, given, before)
        let shown = is_legal or !only_legal
        if shown:
            show_button(screen, game, action, arguments, given.numbers)
        screen.close_box(position, around, shown, before)
        more = next_choice(arguments, given)

# Adds a click on the current widget, and returns whether it is legal. Beside the mouse
# nothing can be clicked, so there it only returns.
fun<G, A, M> add_legal_click(Screen<A> screen, G game, M action, GivenNumbers given, ScreenMark before) -> Bool:
    if screen.can_skip(action):
        return false
    add_click(screen, game, action, given, 1)
    let is_legal = false
    if screen.targets.size() != before.targets:
        is_legal = screen.targets.back().legal
    if screen.beside:
        screen.forget_targets(before.targets)
    return is_legal

# Adds to the title of a button the names of the arguments that have their own values.
# `position` is that of the next one in `arguments`.
fun<T, Paths> add_names(String title, T fields, Paths paths, Vector<ActionArgument> arguments, ActionNumbers numbers, Int position):
    if paths is FieldPaths<>:
        return
    else:
        add_each_name(title, fields, paths, arguments, numbers, position)

fun<T, Paths> add_each_name(String title, T fields, Paths paths, Vector<ActionArgument> arguments, ActionNumbers numbers, Int position):
    for argument, path of fields, paths:
        add_name(title, argument, path, arguments, numbers, position)

fun<T, C> add_name(String title, T argument, C path, Vector<ActionArgument> arguments, ActionNumbers numbers, Int position):
    let source : argument(C)
    if source is OwnValue:
        if !is_single_number(argument):
            if is_open(T):
                let paths : paths_type(C)
                add_names(title, argument, paths, arguments, numbers, position)
                return
        title.append(" ")
        title.append(name_of_value(argument, path, numbers.get(position)))
    position = position + 1

# The name of a value of an argument: that of `value_titles`, or its own.
fun<T, C> name_of_value(T argument, C path, Int number) -> String:
    let titles : value_titles(C)
    for names of titles:
        if names is Vector<String>:
            if names.size() != 0:
                return names.get(number - value_bounds(argument).low)
    let named = argument
    if named is Bool:
        return yes_or_no(number != 0)
    if named is Enum:
        named.from_int(number)
        return s(named.as_string_literal())
    return to_string(number)

# What a button shows: its title, or what `button_content` gives to the action.
fun<G, A, M> show_button(Screen<A> screen, G game, M action, Vector<ActionArgument> arguments, ActionNumbers numbers):
    let path : Path<M>
    let content : button_content(Path<M>)
    if content is ActionTitle:
        let title = action_title(type_name(M), type_name(G))
        let position = 0
        let paths : paths_type(Path<M>)
        add_names(title, action, paths, arguments, numbers, position)
        show_text(screen, "Button", title)
    else:
        if screen.described:
            screen.describe("Button"s)
        let shown = action
        let position = 0
        for field of shown:
            take_numbers(field, numbers, position)
        let nothing : Events<>
        show_widget(screen, game, content, shown, path, nothing)
        screen.boxes.lay_over()
        screen.boxes.now().centers = true
    screen.boxes.pad(screen.boxes.look.padding, 0, 0)

fun<G, A, V, C, P> show(Screen<A> screen, G game, ActionTitle widget, V value, C path, P pending) -> Bool:
    show_text(screen, "Caption", action_title(type_name(V), type_name(G)))
    return true

fun<G, A, V, C, P, Actions...> show(Screen<A> screen, G game, ActionButtons<Actions...> widget, V value, C path, P pending) -> Bool:
    show_row_of_buttons(screen, game, widget, "ActionButtons", false)
    return true

fun<G, A, V, C, P, Actions...> show(Screen<A> screen, G game, LegalButtons<Actions...> widget, V value, C path, P pending) -> Bool:
    show_row_of_buttons(screen, game, widget, "LegalButtons", true)
    return screen.boxes.has_children()

fun<G, A, K> show_row_of_buttons(Screen<A> screen, G game, K widget, StringLiteral name, Bool only_legal):
    if screen.described:
        screen.describe(s(name))
        screen.list_children()
    for action of widget:
        show_buttons(screen, game, action, only_legal)
    screen.boxes.now().flows = true
    screen.boxes.lay_in_line(0)

# A spot for each legal choice of the arguments that have their own value.
fun<G, A, GivesPixels K, M, D> show_spots(Screen<A> screen, G game, K widget, M action, D content):
    screen.list_children()
    if screen.is_over or screen.can_skip(action):
        return
    let arguments = arguments_of(screen, game, action)
    let given = given_numbers(arguments)
    if !screen.beside and !screen.can_skip(action):
        add_after_selecting(screen, game, action, given, -1, 1)
    let more = first_choice(arguments, given)
    while more:
        let before = screen.mark()
        let around = screen.boxes.current
        let position = screen.open_box()
        if screen.beside:
            screen.boxes.put_beside()
        let x = 0
        let y = 0
        let shown = add_legal_click(screen, game, action, given, before)
        if shown:
            shown = pixel_now(widget, game, given.numbers, screen.viewer, x, y)
        if shown:
            screen.describe("Spot"s)
            let made = action
            let next = 0
            for field of made:
                take_numbers(field, given.numbers, next)
            let path : Path<M>
            let nothing : Events<>
            shown = show_widget(screen, game, content, made, path, nothing)
            screen.boxes.lay_over()
            screen.boxes.now().x = x
            screen.boxes.now().y = y
        screen.close_box(position, around, shown, before)
        more = next_choice(arguments, given)
    screen.boxes.lay_at_pixels(false)
    screen.size(0, 0)

fun<G, A, V, C, P, M, Function X, Function Y, K> show(Screen<A> screen, G game, ActionSpots<M, X, Y, K> widget, V value, C path, P pending) -> Bool:
    show_spots(screen, game, widget, widget.action, widget.child)
    return true

fun<G, A, V, C, P, M, Function F, K> show(Screen<A> screen, G game, ActionSpotsAt<M, F, K> widget, V value, C path, P pending) -> Bool:
    show_spots(screen, game, widget, widget.action, widget.child)
    return true
