# ui.ui_value

The numbers that a click passes to an action, such as the position of the
square that was clicked. `ui.scene` imports this.

```rlc
import ui.ui_value
```

It also imports [`ui.call_now`](../ui/call_now.md), [`ui.emitter`](../ui/emitter.md), [`ui.screen`](../ui/screen.md), [`ui.signatures`](../ui/signatures.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/ui_value.rl)

## UIValue

```rlc
trait<T> UIValue:
    fun<G, Language L> value_code(Emitter<G, L> out, T value) -> ValueCode
    fun<G, S> value_now(Screen<S> screen, G game, T value) -> GivenNumber
```

A number that you pass to an action or to a function: a `Constant`, the
position of what was clicked, or what is `Selected`.

`value_code` returns the text that computes the number in the generated
interface. In Python:

- `Constant<1>` gives `1`
- the I of `for<I> Game.units[I]` gives `self.indices[0]`
- `Add<I, Constant<1>>` gives `self.indices[0] + 1`
- `Selected<"unit">` gives `selected(state, "unit")`.

A click on a unit with `OnClick<GameHeal, I, Constant<1>>` then runs
`unit = self.indices[0]` and `amount = 1`.

`value_now` returns the number itself, for `ui.show`.

You only write these to add a kind of number of your own. The one in the example
is the double of another number.

**Example:**

```rl
cls<UIValue A> Double:
    A number

fun<G, Language L, A> value_code(Emitter<G, L> out, Double<A> value) -> ValueCode:
    let number = given_code(out, value.number)
    number.code = "2 * ("s + number.code + ")"s
    return number

fun<G, S, A> value_now(Screen<S> screen, G game, Double<A> value) -> GivenNumber:
    let given = any_value_now(screen, game, value.number)
    given.number = 2 * given.number
    return given
```

Pass twice one as the amount to heal.

| Before | After |
| --- | --- |
| ![UIValue before](../../imgs/ui/reference/UIValue_before.png) | ![UIValue after](../../imgs/ui/reference/UIValue_after.png) |

**Satisfied by:** [`Add`](#add), [`Call`](#call), [`Constant`](#constant), [`OwnValue`](#ownvalue), [`Selected`](#selected).

## Constant

```rlc
cls<Int N> Constant
```

Always the same number. For a `Bool` write 0 or 1, and for an enum the
position of the value.

**Example:**

```rl
map simulation_events:
    for<I> Game.units[I] -> OnClick<GameHeal, I, Constant<1>>
```

Heal the clicked unit by one.

| Before | After |
| --- | --- |
| ![Constant before](../../imgs/ui/reference/Constant_before.png) | ![Constant after](../../imgs/ui/reference/Constant_after.png) |

**Satisfies:** [`UIValue`](#uivalue).

## PathIndex

```rlc
cls<T, Int N> PathIndex
```

The position of an element in its list, starting from 0. You do not write
it: `for<I>` makes it, and `I` is its name. `N` is 0 for the outermost list,
so in the example `Y` is `PathIndex<Int, 0>` and `X` is `PathIndex<Int, 1>`.

**Example:**

```rl
map simulation_events:
    for<X, Y> Game.board[Y][X] -> OnClick<GameMark, X, Y>
```

Click the upper right square to mark column 2, row 0.

| Before | After |
| --- | --- |
| ![PathIndex before](../../imgs/ui/reference/PathIndex_before.png) | ![PathIndex after](../../imgs/ui/reference/PathIndex_after.png) |

## Get

```rlc
cls<Exactly<PathIndex> I, Q> Get:
    I index
```

A field of the clicked element. Use it when the action needs something other
than the position. In the example, `pick` gets the `id` of the unit.

**Example:**

```rl
map simulation_events:
    for<I> Game.units[I] -> OnClick<GamePick, Get<I, Unit.id>>
```

Click the second unit to read its ID, 8.

| Before | After |
| --- | --- |
| ![Get before](../../imgs/ui/reference/Get_before.png) | ![Get after](../../imgs/ui/reference/Get_after.png) |

## Add

```rlc
cls<UIValue A, UIValue B> Add:
    A left
    B right
```

The sum of two numbers. In the example, the units are counted from 1.

**Example:**

```rl
map simulation_events:
    for<I> Game.units[I] -> OnClick<GamePick, Add<I, Constant<1>>>
```

Click the second unit to add one to index 1.

| Before | After |
| --- | --- |
| ![Add before](../../imgs/ui/reference/Add_before.png) | ![Add after](../../imgs/ui/reference/Add_after.png) |

**Satisfies:** [`UIValue`](#uivalue).

## Selected

```rlc
cls<StringLiteral Name> Selected
```

What the player selected with a `Select` of the same name. While nothing is
selected, the action is not legal.

**Example:**

```rl
map argument:
    GameHeal.unit -> Selected<"unit">

map simulation_events:
    for<I> Game.units[I] -> OnClick<Select<"unit">, I>
```

Click the second unit to select it.

| Before | After |
| --- | --- |
| ![Selected before](../../imgs/ui/reference/Selected_before.png) | ![Selected after](../../imgs/ui/reference/Selected_after.png) |

**Satisfies:** [`NamesSelection`](#namesselection), [`UIValue`](#uivalue).

### Functions on Selected

```rlc
fun<StringLiteral Name> selected_name(Selected<Name> value) -> StringLiteral
```

## NamesSelection

```rlc
trait<T> NamesSelection:
    fun selected_name(T value) -> StringLiteral
```

A value that is what is selected, and nothing else.

Click the second unit to select it.

| Before | After |
| --- | --- |
| ![NamesSelection before](../../imgs/ui/reference/NamesSelection_before.png) | ![NamesSelection after](../../imgs/ui/reference/NamesSelection_after.png) |

**Satisfied by:** [`Selected`](#selected).

## Call

```rlc
cls<Function F, UIValue... Args> Call:
    Args args...
```

What a function returns. The function takes the game and the numbers after
it, and returns an `Int`. In the example, a click gives a unit all the
health it lacks.

If the function has a precondition, the click does nothing while it is
false.

**Example:**

```rl
fun missing_health(Game game, Int unit) -> Int:
    return 10 - game.units[unit].health

map simulation_events:
    for<I> Game.units[I] -> OnClick<GameHeal, I, Call<missing_health, I>>
```

Calculate how much health the middle unit needs.

| Before | After |
| --- | --- |
| ![Call before](../../imgs/ui/reference/Call_before.png) | ![Call after](../../imgs/ui/reference/Call_after.png) |

**Satisfies:** [`UIValue`](#uivalue).

## Functions

```rlc
fun<G, Language L> known_code(Emitter<G, L> out, String code) -> ValueCode
```

Returns a number that always has a value.

```rlc
fun<G, Language L> optional_code(Emitter<G, L> out, String code) -> ValueCode
```

Returns a number that has no value at times.

```rlc
fun<G, Language L, V> any_code(Emitter<G, L> out, V value) -> ValueCode
```

Returns how the interface computes a value, whose type is a `UIValue`.

```rlc
fun<G, Language L, V> given_code(Emitter<G, L> out, V value) -> ValueCode
```

As `any_code`, for a value that is not that of a button.

```rlc
fun<G, S, V> any_value_now(Screen<S> screen, G game, V value) -> GivenNumber
```

Returns the number that a value has now, whose type is a `UIValue`.

```rlc
fun<G, Language L, Int N> value_code(Emitter<G, L> out, Constant<N> value) -> ValueCode
fun<G, S, Int N> value_now(Screen<S> screen, G game, Constant<N> value) -> GivenNumber
fun<G, Language L, Int N> value_code(
    Emitter<G, L> out,
    PathIndex<Int, N> value
) -> ValueCode
fun<G, S, Int N> value_now(
    Screen<S> screen,
    G game,
    PathIndex<Int, N> value
) -> GivenNumber
fun<G, Language L, Int N, Q> value_code(
    Emitter<G, L> out,
    Get<PathIndex<Int, N>, Q> value
) -> ValueCode
fun<G, S, Int N, Q> value_now(
    Screen<S> screen,
    G game,
    Get<PathIndex<Int, N>, Q> value
) -> GivenNumber
fun<G, Language L, A, B> value_code(Emitter<G, L> out, Add<A, B> value) -> ValueCode
fun<G, S, A, B> value_now(Screen<S> screen, G game, Add<A, B> value) -> GivenNumber
fun<G, Language L, StringLiteral Name> value_code(
    Emitter<G, L> out,
    Selected<Name> value
) -> ValueCode
fun<G, S, StringLiteral Name> value_now(
    Screen<S> screen,
    G game,
    Selected<Name> value
) -> GivenNumber
fun<G, Language L, Function F, Args...> value_code(
    Emitter<G, L> out,
    Call<F, Args...> value
) -> ValueCode
fun<G, S, Function F, Args...> value_now(
    Screen<S> screen,
    G game,
    Call<F, Args...> value
) -> GivenNumber
```

## The arguments of buttons

### OwnValue

```rlc
cls OwnValue
```

Makes a button for each value of an argument. An argument without a rule
already does this. You only need it to undo a more general rule: in the
example, arguments of type `Paint` are always 0, except the one of
`GamePaint`.

**Example:**

```rl
map argument:
    Paint -> Constant<0>
    GamePaint.color -> OwnValue
```

Give each paint color its own button.

| Before | After |
| --- | --- |
| ![OwnValue before](../../imgs/ui/reference/OwnValue_before.png) | ![OwnValue after](../../imgs/ui/reference/OwnValue_after.png) |

**Satisfies:** [`UIValue`](#uivalue).

### argument

```rlc
map argument -> UIValue:
    for<T> T -> OwnValue
```

Where a button takes the arguments of an action from. Write a rule for one
argument, or for every argument of a type. An argument without a rule gets a
button for each of its values. `ActionSpots` uses these rules too.

**Example:**

```rl
map argument:
    Paint -> Constant<0>
    GameHeal.unit -> Selected<"unit">
    GameHeal.amount -> Constant<1>
```

Selecting a unit supplies the missing argument and enables Heal.

| Before | After |
| --- | --- |
| ![argument before](../../imgs/ui/reference/argument_before.png) | ![argument after](../../imgs/ui/reference/argument_after.png) |

If an argument is a class, write a rule for each of its fields, such as
`GameMove.position.x`.

### Titles

```rlc
cls<Int Count, StringLiteral[Count] Names> Titles:
    Vector<String> names
```

Names for the values of an argument, starting from the smallest. The rules
of `value_titles` give them.

Replace the enum names with custom button titles.

| Before | After |
| --- | --- |
| ![Titles before](../../imgs/ui/reference/Titles_before.png) | ![Titles after](../../imgs/ui/reference/Titles_after.png) |

#### Methods of Titles

```rlc
fun init()
```

### value_titles

```rlc
map value_titles -> Exactly<Titles>:
    for<T> T -> Titles<[]>
```

The names of the values of an argument, on the buttons. Write a rule for one
argument, or for every argument of a type. Without a rule, you see the name of
an enum value, "no" and "yes" for a `Bool`, and the number for a `BInt`.

**Example:**

```rl
map value_titles:
    GamePaint.color -> Titles<["warm", "cold"]>
```

Replace the enum names with custom button titles.

| Before | After |
| --- | --- |
| ![value_titles before](../../imgs/ui/reference/value_titles_before.png) | ![value_titles after](../../imgs/ui/reference/value_titles_after.png) |

### Functions

```rlc
fun<G, Language L> value_code(Emitter<G, L> out, OwnValue value) -> ValueCode
fun<G, S> value_now(Screen<S> screen, G game, OwnValue value) -> GivenNumber
```
