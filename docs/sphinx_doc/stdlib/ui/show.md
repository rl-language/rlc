# ui.show

Shows a game on a `Screen`: what is there, where it is, and what can be clicked.

It follows the rules of `to_scene` and `simulation_events` for the state that the
game is in. There is a `show` for each widget. Everything that a widget draws is in its
box, whose size `show` gives. The box of a widget is inside of the box of the one that
contains it:

**Example:**

```rl
walk 1: show the widgets inside, then choose the size of this one
walk 2: give a place in the window to each box, from the outermost
```

Changing the container rearranges the same child boxes.

| Before | After |
| --- | --- |
| ![show before](../../imgs/ui/reference/show_before.png) | ![show after](../../imgs/ui/reference/show_after.png) |

The text of a `Screen` has a line for each widget, with its place, its size, and
what a click does:

**Example:**

```rl
slots: Grid2D  8,34 204x204    (ui.rl:17:5)
  [0]: Grid<3>  8,34 204x64
    [0]: Switch > Square "X" red  8,34 64x64  target 0: GameMark {x: 0, y: 0} (not legal)
    [1]: Switch > Square  78,34 64x64  target 1: GameMark {x: 1, y: 0}
```

Legal targets gain a green outline. Occupied cells stay unmarked.

| Before | After |
| --- | --- |
| ![show before](../../imgs/ui/reference/show2_before.png) | ![show after](../../imgs/ui/reference/show2_after.png) |

```rlc
import ui.show
```

It also imports [`action`](../action.md), [`string`](../string.md), [`collections.vector`](../collections/vector.md), [`ui.scene`](../ui/scene.md), [`ui.pending_events`](../ui/pending_events.md), [`ui.targets`](../ui/targets.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/show.rl)

## Showable

```rlc
trait<V, T> Showable:
    fun<G, A, C, P> show(Screen<A> screen, G game, T widget, V value, C path, P pending) -> Bool
```

A widget T that can be shown for a V. `show` gives a size to its box, and returns false
when there is nothing to see now. The box is then forgotten, with what is inside.

Write one for a widget of your own, beside its `emit`. Here a `Bar` shows a number
as a bar. `describe` says what one sees, for the text of the screen. Without it, that
is the name of the widget.

**Example:**

```rl
fun<G, A, V, C, P, Int Max, Int Width> show(Screen<A> screen, G game, Bar<Max, Width> widget, V value, C path, P pending) -> Bool:
    screen.size(Width, 12)
    screen.describe("Bar "s + value_text(value) + " of "s + to_string(Max))
    return true
```

A bar with a value of seven out of ten, illustrated with two rectangles.

| Before | After |
| --- | --- |
| ![Showable before](../../imgs/ui/reference/Showable_before.png) | ![Showable after](../../imgs/ui/reference/Showable_after.png) |

## Texts

```rlc
fun widget_name(String full) -> String
```

The name of a widget with what it takes, but not the widgets inside of it:
`Boxed<Area{padding: 8}>` for `Boxed<Area{padding: 8}, Column<...>>`.

```rlc
fun<A, K> widget_text(Screen<A> screen, K widget) -> String
```

What a widget is, for the text of the screen.

```rlc
fun<A> describe_widget(Screen<A> screen, StringLiteral name)
```

Writes it as what the current widget is.

```rlc
fun<A> short_widget_name(Screen<A> screen, StringLiteral name) -> String
```

Not part of widget_text, which is compiled for each type of widget.

```rlc
fun is_plain_argument(String part) -> Bool
```

Whether an argument of a widget is a value or a function, and not a type. The
names of types start with a capital letter.

```rlc
fun<V> value_text(V value) -> String
```

The text of a value, as a `Label` writes it.

```rlc
fun<V> value_length(V value) -> Int
```

How many characters `value_text` returns. It makes no copy of a `String`.

```rlc
fun quoted_text(String text) -> String
```

```rlc
fun<A> rule_text(Screen<A> screen, StringLiteral location) -> String
```

The file, line and column of a rule, without the directory. It is empty for the
rules of the library.

```rlc
fun short_location(String full) -> String
```

```rlc
fun<A, P> label_step(Screen<A> screen, P path)
```

Labels the next box with the last step of a path: slots, or \[2\]

```rlc
fun<A> label_index_or_name(Screen<A> screen, StringLiteral name, Int before, Int count)
```

Not part of label_step, which is compiled for each path.

```rlc
fun<A> index_or_name(
    Screen<A> screen,
    StringLiteral name,
    Int before,
    Int count
) -> String
```

The last of the first `count` indices, or `name` when only those `before` it are
known.

```rlc
fun last_step(String place) -> String
```

The last step of a place: slots, or \[2\]

## Numbers in the values

```rlc
fun<T> any_number(T value) -> Int
```

The number that a value is, as an `Int` or a `BInt`.

```rlc
fun<T, Q> number_at(T value, Q selector) -> Int
```

The number in the field that a path names.

```rlc
fun<A, T> add_element_numbers(Screen<A> screen, T element, Int depth)
```

Keeps the numbers in the fields of an element, for `Get`. `depth` says which of the
lists around the widget has it.

```rlc
fun<A, T, Paths> append_element_numbers(
    Screen<A> screen,
    T element,
    Paths paths,
    Int depth
)
fun<P> path_key(P path) -> StringLiteral
```

## What can be clicked

### ShowsEvents

```rlc
trait<T> ShowsEvents:
    fun<G, A> show_own_events(Screen<A> screen, G game, T widget)
```

A widget that has its own events, as `Button` and `WithEvents`.

**Satisfied by:** [`Button`](../ui/drawable.md#button), [`WithEvents`](../ui/drawable.md#withevents).

### Functions

```rlc
fun<G, A, E> add_event(Screen<A> screen, G game, E event, String rule)
```

Adds what a click on the current widget does for an event. `rule` says where it is
written.

```rlc
fun<G, A, StringLiteral Title, H...> show_own_events(
    Screen<A> screen,
    G game,
    Button<Title, H...> widget
)
fun<G, A, K, H...> show_own_events(Screen<A> screen, G game, WithEvents<K, H...> widget)
```

```rlc
fun<G, A, E> add_own_event(Screen<A> screen, G game, E event)
```

The rule of the widget is on its line already.

```rlc
fun<G, A, K, P> add_widget_targets(Screen<A> screen, G game, K widget, P pending)
```

Adds what a click on a widget does: its own events, and those of the values
around it, which wait for a widget that is `Clickable`.

## Traversal

```rlc
fun<G, A> show_game(Screen<A> screen, G game)
```

Shows the whole game to the viewer of the screen, and finds where everything is.

```rlc
fun<G, A, V, C, P> show_value(
    Screen<A> screen,
    G game,
    V value,
    C path,
    P pending
) -> Bool
```

Shows a value with the widget that `to_scene` gives it.

```rlc
fun<G, A, K, V, C, P> show_part(
    Screen<A> screen,
    G game,
    K widget,
    V value,
    C path,
    P pending
) -> Bool
```

Shows a part of the game with some widget. The events of its rules wait for a
widget that takes them.

```rlc
fun<G, A, K, V, C, P> show_widget(
    Screen<A> screen,
    G game,
    K widget,
    V value,
    C path,
    P pending
) -> Bool
```

Shows a widget in a box of its own, with what a click on it does.

```rlc
fun<G, A, K, V, C, P> show_inside(
    Screen<A> screen,
    G game,
    K widget,
    V value,
    C path,
    P pending
) -> Bool
```

Shows a widget in the box that is open, without its own clicks.

```rlc
fun<G, A, K, V, C, P> show_children(
    Screen<A> screen,
    G game,
    K widget,
    V value,
    C path,
    P pending
) -> Bool
```

Shows the widgets inside of a widget, for the same value. Returns false when none of
them shows anything.

```rlc
fun<G, A, K, V, C, P> show_over(
    Screen<A> screen,
    G game,
    K widget,
    V value,
    C path,
    P pending
) -> Bool
```

Shows them on top of each other, which also makes a widget with a single one inside as
large as that one.

```rlc
fun<G, A, K, V, C, P> show_child(
    Screen<A> screen,
    G game,
    K widget,
    Int wanted,
    V value,
    C path,
    P pending
) -> Bool
```

Shows only the one of them at a position.

```rlc
fun given_size(Size given, Int usual) -> Int
```

The size that a rule gives, or the usual one.

## Texts, shapes and pictures

```rlc
fun<G, A, V, C, P, Text T> show(
    Screen<A> screen,
    G game,
    Label<T> widget,
    V value,
    C path,
    P pending
) -> Bool
```

```rlc
fun<A> show_text(Screen<A> screen, StringLiteral widget, String text)
```

Gives to the box the size of a text, which is on one line.

```rlc
fun<G, A, V, C, P, Int Width> show(
    Screen<A> screen,
    G game,
    Paragraph<Width> widget,
    V value,
    C path,
    P pending
) -> Bool
```

```rlc
fun size_paragraph(ScreenLayout boxes, String text, Int width)
```

Gives to the current box the size of a text that continues on the next line after
`width` pixels. It is only cut between two words.

```rlc
fun<G, A, V, C, P> show(
    Screen<A> screen,
    G game,
    EnumLabel widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Style S> show(
    Screen<A> screen,
    G game,
    Square<S> widget,
    V value,
    C path,
    P pending
) -> Bool
```

```rlc
fun color_text(Color color) -> String
```

red, rgb(10, 20, 30), or nothing for the color of the theme.

```rlc
fun<T> any_color_text(T color) -> String
```

The text of a Palette, a Rgb or a Color.

```rlc
fun<G, A, V, C, P, StringLiteral Title> show(
    Screen<A> screen,
    G game,
    Caption<Title> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P> show(
    Screen<A> screen,
    G game,
    Unseen widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, StringLiteral Pattern, Int Width, Int Height> show(
    Screen<A> screen,
    G game,
    PictureOf<Pattern, Width, Height> widget,
    V value,
    C path,
    P pending
) -> Bool
```

```rlc
fun picture_name(String pattern, String value) -> String
```

The name of the file of a `PictureOf`: the pattern with the value in place of {}.

```rlc
fun<G, A, V, C, P, StringLiteral File, Int Width, Int Height> show(
    Screen<A> screen,
    G game,
    Picture<File, Width, Height> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Circle Drawn> show(
    Screen<A> screen,
    G game,
    Ring<Drawn> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Rectangle R> show(
    Screen<A> screen,
    G game,
    Filled<R> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, StringLiteral Title, H...> show(
    Screen<A> screen,
    G game,
    Button<Title, H...> widget,
    V value,
    C path,
    P pending
) -> Bool
```

## Layout

```rlc
fun<G, A, V, C, P, K...> show(
    Screen<A> screen,
    G game,
    Column<K...> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, K...> show(
    Screen<A> screen,
    G game,
    Row<K...> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Int Width, K...> show(
    Screen<A> screen,
    G game,
    Wrap<Width, K...> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, K...> show(
    Screen<A> screen,
    G game,
    Layers<K...> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, K> show(
    Screen<A> screen,
    G game,
    Unmarked<K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, K> show(
    Screen<A> screen,
    G game,
    InputBlocking<K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, K> show(
    Screen<A> screen,
    G game,
    Framed<K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Area Drawn, K> show(
    Screen<A> screen,
    G game,
    Boxed<Drawn, K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Sizes S, K> show(
    Screen<A> screen,
    G game,
    WithSizes<S, K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Buttons B, K> show(
    Screen<A> screen,
    G game,
    WithButtons<B, K> widget,
    V value,
    C path,
    P pending
) -> Bool
```

```rlc
fun<G, A, V, C, P, Int Percent, K> show(
    Screen<A> screen,
    G game,
    Scaled<Percent, K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, View Window, K> show(
    Screen<A> screen,
    G game,
    Viewport<Window, K> widget,
    V value,
    C path,
    P pending
) -> Bool
```

The place of what is inside of a `Scaled` or a `Viewport` is counted in its own
pixels, from its corner.

```rlc
fun<G, A, V, C, P, StringLiteral Title, K> show(
    Screen<A> screen,
    G game,
    Titled<Title, K> widget,
    V value,
    C path,
    P pending
) -> Bool
```

The title is there also when nothing is after it.

```rlc
fun<A> add_title(Screen<A> screen, String title)
```

Opens and closes the box of the text before a widget.

```rlc
fun<G, A, V, C, P, K, Tip> show(
    Screen<A> screen,
    G game,
    WithTooltip<K, Tip> widget,
    V value,
    C path,
    P pending
) -> Bool
```

What is beside the mouse when it rests on the first widget comes after it.

```rlc
fun<G, A, V, C, P, StringLiteral Name, K> show(
    Screen<A> screen,
    G game,
    Tooltip<Name, K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, K, H...> show(
    Screen<A> screen,
    G game,
    WithEvents<K, H...> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, K> show(
    Screen<A> screen,
    G game,
    Stacked<K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, K> show(
    Screen<A> screen,
    G game,
    Centered<K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Int Milliseconds, K> show(
    Screen<A> screen,
    G game,
    Glides<Milliseconds, K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, K> show(
    Screen<A> screen,
    G game,
    EveryIndex<K> widget,
    V value,
    C path,
    P pending
) -> Bool
```

It is there while the mouse is over something that selects a value under the
same name, and takes no room.

## Animations, which take no room

```rlc
fun<G, A, V, C, P, Action, Function F> show(
    Screen<A> screen,
    G game,
    Animation<Action, F> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Int Milliseconds, K> show(
    Screen<A> screen,
    G game,
    Lasts<Milliseconds, K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Int Milliseconds, K> show(
    Screen<A> screen,
    G game,
    Delayed<Milliseconds, K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Start, End, K> show(
    Screen<A> screen,
    G game,
    Travels<Start, End, K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, At, Int Pixels, K> show(
    Screen<A> screen,
    G game,
    Rises<At, Pixels, K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Function F, K> show(
    Screen<A> screen,
    G game,
    Follows<F, K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, At, Circle Drawn> show(
    Screen<A> screen,
    G game,
    Expands<At, Drawn> widget,
    V value,
    C path,
    P pending
) -> Bool
```

Nothing plays until the action is made.

```rlc
fun<G, A, K, V, C, P> show_moving(
    Screen<A> screen,
    G game,
    K widget,
    V value,
    C path,
    P pending
) -> Bool
```

## What a function returns, and what one player sees

### Unclickable

```rlc
trait<T> Unclickable:
    fun _is_unclickable(T widget)
```

A widget where nothing can be clicked, whatever the rules say.

**Satisfied by:** [`EnumLabel`](../ui/drawable.md#enumlabel), [`Label`](../ui/drawable.md#label), [`Paragraph`](../ui/drawable.md#paragraph).

### Functions

```rlc
fun<G, A, V, C, P, Function F, K, Rest...> show(
    Screen<A> screen,
    G game,
    When<F, K, Rest...> widget,
    V value,
    C path,
    P pending
) -> Bool
fun yes_or_no(Bool holds) -> String
fun<G, A, V, C, P, K...> show(
    Screen<A> screen,
    G game,
    Switch<K...> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P> show(
    Screen<A> screen,
    G game,
    CurrentValue widget,
    V value,
    C path,
    P pending
) -> Bool
```

```rlc
fun<G, A, V, T, P> show_held(
    Screen<A> screen,
    G game,
    V value,
    T option,
    P pending
) -> Bool
```

Shows the value if it is a T, which is the type of `option`.

```rlc
fun<G, A, V, C, P, K, Rest...> show(
    Screen<A> screen,
    G game,
    OwnerOnly<K, Rest...> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Function F, K> show(
    Screen<A> screen,
    G game,
    Computed<F, K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Function F, K, Args...> show(
    Screen<A> screen,
    G game,
    ComputedFor<F, K, Args...> widget,
    V value,
    C path,
    P pending
) -> Bool
```

```rlc
fun can_have_targets(type K) -> Bool
```

Whether there may be something to click in a widget. Those that only show a text or a
picture have nothing.

```rlc
fun<G, A, V, C, P, Function F, Circle Drawn, K> show(
    Screen<A> screen,
    G game,
    Disc<F, Drawn, K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Function F, K> show(
    Screen<A> screen,
    G game,
    Tinted<F, K> widget,
    V value,
    C path,
    P pending
) -> Bool
```

The circle is there also when nothing is inside of it.

```rlc
fun<G, A, V, C, P, Function F, Stroke S> show(
    Screen<A> screen,
    G game,
    Polygon<F, S> widget,
    V value,
    C path,
    P pending
) -> Bool
```

The corners are written after the name. The shape takes no room.

## Fields

```rlc
fun<G, A, V, C, P, Q, K...> show(
    Screen<A> screen,
    G game,
    Field<Q, K...> widget,
    V value,
    C path,
    P pending
) -> Bool
```

```rlc
fun<G, A, K, T, C, P> show_element(
    Screen<A> screen,
    G game,
    K widget,
    T element,
    C path,
    P pending
) -> Bool
```

Shows a part of a value, with the widget given in `widget` if there is one,
otherwise with that of its type.

```rlc
fun<G, A, T, C, P> show_named(
    Screen<A> screen,
    G game,
    String name,
    T field,
    C path,
    P pending
)
```

Shows a field after its name, in a box of its own.

```rlc
fun<G, A, V, C, P, K...> show(
    Screen<A> screen,
    G game,
    Fields<K...> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P> show(
    Screen<A> screen,
    G game,
    Unnamed widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Paths...> show(
    Screen<A> screen,
    G game,
    NamedFields<Paths...> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, Q, V, C, P> show_selected(
    Screen<A> screen,
    G game,
    Q selector,
    V value,
    C path,
    P pending
)
```

## Collections

### Listed

```rlc
trait<T> Listed:
    fun element_count(T collection) -> Int
    fun<G, A, K, C, P> show_at(Screen<A> screen, G game, K widget, T collection, Int position, C path, P pending) -> Bool
    fun<Q> number_of_element(T collection, Int position, Q selector) -> Int
    fun pixel_of_element(T collection, Int position, Int x, Int y)
```

An array or a list, which `show` goes through in the same way: it shows the
element at a position, and reads the numbers in its fields.

**Satisfied by:** [`BoundedVector`](../collections/vector.md#boundedvector), [`Vector`](../collections/vector.md#vector).

### Functions

```rlc
fun<G, A, K, T, C, P> show_item(
    Screen<A> screen,
    G game,
    K widget,
    T element,
    Int position,
    C path,
    P pending
) -> Bool
```

Shows the element at a position of a collection.

```rlc
fun<G, A, K, Listed V, C, P> show_items(
    Screen<A> screen,
    G game,
    K widget,
    V value,
    Int count,
    C path,
    P pending
) -> Bool
```

Shows the elements of a collection. It shows nothing when all of them do, but an
empty one is there.

```rlc
fun<T, Int N> element_count(T[N] collection) -> Int
fun<T, Int N, G, A, K, C, P> show_at(
    Screen<A> screen,
    G game,
    K widget,
    T[N] collection,
    Int position,
    C path,
    P pending
) -> Bool
fun<T, Int N, Q> number_of_element(T[N] collection, Int position, Q selector) -> Int
fun<T, Int N> pixel_of_element(T[N] collection, Int position, Int x, Int y)
fun<T> element_count(Vector<T> collection) -> Int
fun<T, G, A, K, C, P> show_at(
    Screen<A> screen,
    G game,
    K widget,
    Vector<T> collection,
    Int position,
    C path,
    P pending
) -> Bool
fun<T, Q> number_of_element(Vector<T> collection, Int position, Q selector) -> Int
fun<T> pixel_of_element(Vector<T> collection, Int position, Int x, Int y)
fun<T, Int N> element_count(BoundedVector<T, N> collection) -> Int
fun<T, Int N, G, A, K, C, P> show_at(
    Screen<A> screen,
    G game,
    K widget,
    BoundedVector<T, N> collection,
    Int position,
    C path,
    P pending
) -> Bool
fun<T, Int N, Q> number_of_element(
    BoundedVector<T, N> collection,
    Int position,
    Q selector
) -> Int
fun<T, Int N> pixel_of_element(
    BoundedVector<T, N> collection,
    Int position,
    Int x,
    Int y
)
```

```rlc
fun<T> read_pixel(T pixel, Int x, Int y)
```

Reads the pixel in a value with the fields x and y.

```rlc
fun<G, A, T, Int N, C, P, Int Columns, K...> show(
    Screen<A> screen,
    G game,
    Grid<Columns, K...> widget,
    T[N] value,
    C path,
    P pending
) -> Bool
fun<G, A, T, Int Columns, Int Rows, C, P> show(
    Screen<A> screen,
    G game,
    Grid2D widget,
    T[Columns][Rows] value,
    C path,
    P pending
) -> Bool
fun<G, A, Listed V, C, P, K...> show(
    Screen<A> screen,
    G game,
    List<K...> widget,
    V value,
    C path,
    P pending
) -> Bool
```

```rlc
fun<G, A, Listed V, C, P, X, Y, K...> show(
    Screen<A> screen,
    G game,
    Scatter<X, Y, K...> widget,
    V value,
    C path,
    P pending
) -> Bool
```

The elements are over the squares of a board, and take no room.

## Elements at the pixels that functions of the game give

### GivesPixels

```rlc
trait<T> GivesPixels:
    fun<G> pixel_now(T widget, G game, ActionNumbers numbers, Int viewer, Int x, Int y) -> Bool
```

A widget that puts things at pixels. `pixel_now` writes the pixel for some numbers in
`x` and `y`. It returns false when there is none.

**Satisfied by:** [`ActionSpots`](../ui/drawable.md#actionspots), [`ActionSpotsAt`](../ui/drawable.md#actionspotsat), [`Placed`](../ui/drawable.md#placed), [`PlacedAt`](../ui/drawable.md#placedat).

### Functions

```rlc
fun<G, Function X, Function Y> pixel_of_two(
    Signature<X> across,
    Signature<Y> down,
    G game,
    ActionNumbers numbers,
    Int viewer,
    Int x,
    Int y
) -> Bool
fun<G, Function F> pixel_of_one(
    Signature<F> where,
    G game,
    ActionNumbers numbers,
    Int viewer,
    Int x,
    Int y
) -> Bool
fun<G, Function X, Function Y, K...> pixel_now(
    Placed<X, Y, K...> widget,
    G game,
    ActionNumbers numbers,
    Int viewer,
    Int x,
    Int y
) -> Bool
fun<G, Function F, K...> pixel_now(
    PlacedAt<F, K...> widget,
    G game,
    ActionNumbers numbers,
    Int viewer,
    Int x,
    Int y
) -> Bool
fun<G, Action, Function X, Function Y, K> pixel_now(
    ActionSpots<Action, X, Y, K> widget,
    G game,
    ActionNumbers numbers,
    Int viewer,
    Int x,
    Int y
) -> Bool
fun<G, Action, Function F, K> pixel_now(
    ActionSpotsAt<Action, F, K> widget,
    G game,
    ActionNumbers numbers,
    Int viewer,
    Int x,
    Int y
) -> Bool
```

```rlc
fun<G, A, GivesPixels K, Listed V, C, P> show_placed(
    Screen<A> screen,
    G game,
    K widget,
    V value,
    C path,
    P pending
) -> Bool
```

An element is not there while it has no pixel.

```rlc
fun<G, A, Listed V, C, P, Function X, Function Y, K...> show(
    Screen<A> screen,
    G game,
    Placed<X, Y, K...> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, Listed V, C, P, Function F, K...> show(
    Screen<A> screen,
    G game,
    PlacedAt<F, K...> widget,
    V value,
    C path,
    P pending
) -> Bool
```

## Buttons and spots of the actions

### ActionArgument

```rlc
cls ActionArgument:
    GivenNumber given
    # for what is selected, its name
    Bool is_selected
    StringLiteral selection
    # whether something selected changes it in another way
    Bool depends
    Int low
    Int high
```

A number of an action, as the rules of `argument` give it. When it is its own,
it goes from `low` to `high`, excluded.

### Functions

```rlc
fun<G, A, T, C> append_arguments(
    Screen<A> screen,
    G game,
    T argument,
    C path,
    Vector<ActionArgument> arguments
)
```

Appends the numbers inside an argument of an action. A rule for the argument
gives its only number. Without one, each field has its own rule.

```rlc
fun<G, A, T, Paths> append_all_arguments(
    Screen<A> screen,
    G game,
    T fields,
    Paths paths,
    Vector<ActionArgument> arguments
)
fun<G, A, T, Paths> append_each_argument(
    Screen<A> screen,
    G game,
    T fields,
    Paths paths,
    Vector<ActionArgument> arguments
)
fun<G, A, M> arguments_of(Screen<A> screen, G game, M action) -> Vector<ActionArgument>
fun given_numbers(Vector<ActionArgument> arguments) -> GivenNumbers
```

```rlc
fun first_choice(Vector<ActionArgument> arguments, GivenNumbers given) -> Bool
```

Gives to the arguments that have their own value the smallest one. Returns
false when there is none.

```rlc
fun next_choice(Vector<ActionArgument> arguments, GivenNumbers given) -> Bool
```

Goes to the next choice of the arguments that have their own value, changing the
last ones first. Returns false after the last choice.

```rlc
fun<G, A, M> show_buttons(Screen<A> screen, G game, M action, Bool only_legal)
```

A button for an action, or one for each value of the argument that has its own.
With `only_legal`, the others are not there.

```rlc
fun<G, A, M> add_legal_click(
    Screen<A> screen,
    G game,
    M action,
    GivenNumbers given,
    ScreenMark before
) -> Bool
```

Adds a click on the current widget, and returns whether it is legal. Beside the mouse
nothing can be clicked, so there it only returns.

```rlc
fun<T, Paths> add_names(
    String title,
    T fields,
    Paths paths,
    Vector<ActionArgument> arguments,
    ActionNumbers numbers,
    Int position
)
```

Adds to the title of a button the names of the arguments that have their own values.
`position` is that of the next one in `arguments`.

```rlc
fun<T, Paths> add_each_name(
    String title,
    T fields,
    Paths paths,
    Vector<ActionArgument> arguments,
    ActionNumbers numbers,
    Int position
)
fun<T, C> add_name(
    String title,
    T argument,
    C path,
    Vector<ActionArgument> arguments,
    ActionNumbers numbers,
    Int position
)
```

```rlc
fun<T, C> name_of_value(T argument, C path, Int number) -> String
```

The name of a value of an argument: that of `value_titles`, or its own.

```rlc
fun<G, A, M> show_button(
    Screen<A> screen,
    G game,
    M action,
    Vector<ActionArgument> arguments,
    ActionNumbers numbers
)
```

What a button shows: its title, or what `button_content` gives to the action.

```rlc
fun<G, A, V, C, P> show(
    Screen<A> screen,
    G game,
    ActionTitle widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Actions...> show(
    Screen<A> screen,
    G game,
    ActionButtons<Actions...> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, Actions...> show(
    Screen<A> screen,
    G game,
    LegalButtons<Actions...> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, K> show_row_of_buttons(
    Screen<A> screen,
    G game,
    K widget,
    StringLiteral name,
    Bool only_legal
)
```

```rlc
fun<G, A, GivesPixels K, M, D> show_spots(
    Screen<A> screen,
    G game,
    K widget,
    M action,
    D content
)
```

A spot for each legal choice of the arguments that have their own value.

```rlc
fun<G, A, V, C, P, M, Function X, Function Y, K> show(
    Screen<A> screen,
    G game,
    ActionSpots<M, X, Y, K> widget,
    V value,
    C path,
    P pending
) -> Bool
fun<G, A, V, C, P, M, Function F, K> show(
    Screen<A> screen,
    G game,
    ActionSpotsAt<M, F, K> widget,
    V value,
    C path,
    P pending
) -> Bool
```
