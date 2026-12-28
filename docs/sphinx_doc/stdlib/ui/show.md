# ui.show

Writes the interface of a game as text on a `Screen`, with what can be clicked.

It follows the rules of `to_scene` and `simulation_events` as the generator does,
but for the state that the game is in. There is a `show` for each widget that
shows something, that changes the value, or that chooses what is inside. The
others are only named, with what is inside of them: see `Layout`.

Each line is a widget. It starts with the part of the game, and it ends with
what a click does:

**Example:**

```rl
slots: Grid2D    (ui.rl:17:5)
  [0]: Grid<3>
    [0]: Switch > Square "X" red    target 0: GameMark {x: 0, y: 0} (not legal)
    [1]: Switch > Square    target 1: GameMark {x: 1, y: 0}
```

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

A widget T that can be shown for a V. `show` writes it, and returns false when
there is nothing to see now. What it wrote is then forgotten, with its clicks.

Write one for a widget of your own, beside its `emit`. Here a `Bar` shows a number
as a bar:

**Example:**

```rl
fun<G, A, V, C, P, Int Max, Int Width> show(Screen<A> screen, G game, Bar<Max, Width> widget, V value, C path, P pending) -> Bool:
    screen.line("Bar "s + value_text(value) + " of "s + to_string(Max))
    return true
```

## Layout

```rlc
trait<T> Layout:
    fun is_layout(T widget)
```

A widget that shows what is inside of it, for the same value. It needs no `show`.

**Satisfied by:** [`Animation`](../ui/drawable.md#animation), [`Boxed`](../ui/drawable.md#boxed), [`Button`](../ui/drawable.md#button), [`Column`](../ui/drawable.md#column), [`Delayed`](../ui/drawable.md#delayed), [`Expands`](../ui/drawable.md#expands), [`Filled`](../ui/drawable.md#filled), [`Follows`](../ui/drawable.md#follows), [`Framed`](../ui/drawable.md#framed), [`InputBlocking`](../ui/drawable.md#inputblocking), [`Lasts`](../ui/drawable.md#lasts), [`Layers`](../ui/drawable.md#layers), [`Picture`](../ui/drawable.md#picture), [`Ring`](../ui/drawable.md#ring), [`Rises`](../ui/drawable.md#rises), [`Row`](../ui/drawable.md#row), [`Scaled`](../ui/drawable.md#scaled), [`Travels`](../ui/drawable.md#travels), [`Unmarked`](../ui/drawable.md#unmarked), [`Viewport`](../ui/drawable.md#viewport), [`WithButtons`](../ui/drawable.md#withbuttons), [`WithSizes`](../ui/drawable.md#withsizes), [`Wrap`](../ui/drawable.md#wrap).

## Texts

```rlc
fun widget_name(String full) -> String
```

The name of a widget with what it takes, but not the widgets inside of it:
`Boxed<Area{padding: 8}>` for `Boxed<Area{padding: 8}, Column<...>>`.

```rlc
fun<A, K> widget_text(Screen<A> screen, K widget) -> String
```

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
fun<A, P> place_text(Screen<A> screen, P path) -> String
```

Game.board.slots\[2\]\[0\]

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
fun<T, Paths, Q> number_of_field(T value, Paths paths, Q selector) -> Int
```

```rlc
fun<T> pixel_text(T pixel) -> String
```

120,60 for a value with the fields x and y.

```rlc
fun<T> element_numbers(T element) -> Vector<ElementNumber>
```

The numbers in the fields of an element, for `Get`.

```rlc
fun<T, Paths> append_element_numbers(
    T element,
    Paths paths,
    Vector<ElementNumber> numbers
)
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
fun<A> add_target(Screen<A> screen, ClickTarget<A> target, String rule)
```

Adds a target to the screen, and to the line of its widget.

```rlc
fun<G, A, E> add_event(Screen<A> screen, G game, E event, String rule)
fun<G, A, StringLiteral Title, H...> show_own_events(
    Screen<A> screen,
    G game,
    Button<Title, H...> widget
)
fun<G, A, K, H...> show_own_events(Screen<A> screen, G game, WithEvents<K, H...> widget)
```

```rlc
fun<G, A, K, P> add_widget_targets(Screen<A> screen, G game, K widget, P pending)
```

Adds what a click on a widget does: its own events, and those of the values
around it, which wait for a widget that is `Clickable`.

## Traversal

```rlc
fun<G, A> show_game(Screen<A> screen, G game)
```

Shows the whole game to the viewer of the screen.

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

Shows a widget and what a click on it does.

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

Shows a widget without its own clicks.

```rlc
fun<K> count_children(K widget) -> Int
```

```rlc
fun<G, A, K, V, C, P> show_children(
    Screen<A> screen,
    G game,
    K widget,
    String title,
    V value,
    C path,
    P pending
) -> Bool
```

Writes a widget as `title`, with the widgets inside of it below, or on the same
line when there is one. Shows nothing when they all show nothing.

```rlc
fun<G, A, K, V, C, P> show_child(
    Screen<A> screen,
    G game,
    K widget,
    String title,
    Int wanted,
    V value,
    C path,
    P pending
) -> Bool
```

Shows the child at a position of `widget`, on the same line.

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
fun<G, A, V, C, P, Int Width> show(
    Screen<A> screen,
    G game,
    Paragraph<Width> widget,
    V value,
    C path,
    P pending
) -> Bool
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

## Layout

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
fun<G, A, K, V, C, P> show_titled(
    Screen<A> screen,
    G game,
    String title,
    K child,
    V value,
    C path,
    P pending
) -> Bool
```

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
same name.

## What a function returns, and what one player sees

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
fun<T> append_corners(String text, T corners)
fun<G, A, V, C, P, Function F, Stroke S> show(
    Screen<A> screen,
    G game,
    Polygon<F, S> widget,
    V value,
    C path,
    P pending
) -> Bool
```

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

Shows a field after its name.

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
    fun pixel_of_element(T collection, Int position) -> String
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
    String title,
    V value,
    Int count,
    C path,
    P pending
) -> Bool
```

Shows the elements of a collection below the line of its widget. It shows
nothing when all of them do, but an empty one is there.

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
fun<T, Int N> pixel_of_element(T[N] collection, Int position) -> String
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
fun<T> pixel_of_element(Vector<T> collection, Int position) -> String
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
fun<T, Int N> pixel_of_element(BoundedVector<T, N> collection, Int position) -> String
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
fun<G, A, Listed V, C, P, X, Y, K...> show(
    Screen<A> screen,
    G game,
    Scatter<X, Y, K...> widget,
    V value,
    C path,
    P pending
) -> Bool
```

## Elements at the pixels that functions of the game give

### GivesPixels

```rlc
trait<T> GivesPixels:
    fun<G> pixel_now(T widget, G game, Vector<Int> numbers, Int viewer, String pixel) -> Bool
```

A widget that puts things at pixels. `pixel_now` writes the pixel for some
numbers in `pixel`. It returns false when there is none.

**Satisfied by:** [`ActionSpots`](../ui/drawable.md#actionspots), [`ActionSpotsAt`](../ui/drawable.md#actionspotsat), [`Placed`](../ui/drawable.md#placed), [`PlacedAt`](../ui/drawable.md#placedat).

### Functions

```rlc
fun<G, Function X, Function Y> pixel_of_two(
    Signature<X> across,
    Signature<Y> down,
    G game,
    Vector<Int> numbers,
    Int viewer,
    String pixel
) -> Bool
fun<G, Function F> pixel_of_one(
    Signature<F> where,
    G game,
    Vector<Int> numbers,
    Int viewer,
    String pixel
) -> Bool
fun<G, Function X, Function Y, K...> pixel_now(
    Placed<X, Y, K...> widget,
    G game,
    Vector<Int> numbers,
    Int viewer,
    String pixel
) -> Bool
fun<G, Function F, K...> pixel_now(
    PlacedAt<F, K...> widget,
    G game,
    Vector<Int> numbers,
    Int viewer,
    String pixel
) -> Bool
fun<G, Action, Function X, Function Y, K> pixel_now(
    ActionSpots<Action, X, Y, K> widget,
    G game,
    Vector<Int> numbers,
    Int viewer,
    String pixel
) -> Bool
fun<G, Action, Function F, K> pixel_now(
    ActionSpotsAt<Action, F, K> widget,
    G game,
    Vector<Int> numbers,
    Int viewer,
    String pixel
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
    Int low
    Int high
    Vector<String> names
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
fun given_numbers(Vector<ActionArgument> arguments) -> Vector<GivenNumber>
```

```rlc
fun first_choice(Vector<ActionArgument> arguments, Vector<GivenNumber> numbers) -> Bool
```

Gives to the arguments that have their own value the smallest one. Returns
false when there is none.

```rlc
fun next_choice(Vector<ActionArgument> arguments, Vector<GivenNumber> numbers) -> Bool
```

Goes to the next choice of the arguments that have their own value, changing the
last ones first. Returns false after the last choice.

```rlc
fun<G, A, M> show_buttons(Screen<A> screen, G game, M action, Bool only_legal) -> Bool
```

A button for an action, or one for each value of the argument that has its own.
With `only_legal`, the others are not there. Returns whether there is one.

```rlc
fun<G, A, M> show_button(
    Screen<A> screen,
    G game,
    M action,
    Vector<Int> own,
    String title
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
