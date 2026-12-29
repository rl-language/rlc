# ui.event

What happens when you click something, or move the mouse over it. `ui.scene`
imports this.

```rlc
import ui.event
```

It also imports [`ui.ui_value`](../ui/ui_value.md), [`ui.clicks`](../ui/clicks.md), [`ui.targets`](../ui/targets.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/event.rl)

## Event

```rlc
trait<T> Event:
    fun<G, Language L> add_clicks(Emitter<G, L> out, T event, Vector<ResolvedClick> clicks)
    fun<G, A> add_targets(Screen<A> screen, G game, T event)
```

What happens on a click or under the mouse, such as `OnClick`. Write one in a rule
of `simulation_events`, in a `Button` or in a `WithEvents`.

`add_clicks` adds the clicks to a list, from which the interface is generated.
`add_targets` adds what they do now to the current widget, for `ui.show`. You never
call them.

**Satisfied by:** [`Events`](#events), [`FirstLegal`](#firstlegal), [`OnClick`](#onclick), [`OnHover`](#onhover), [`OnRightClick`](#onrightclick).

## OnClick

```rlc
cls<Action, UIValue... Args> OnClick:
    Args args...
```

Makes an action when you click the widget. After the action come its
arguments, in order.

**Example:**

```rl
map simulation_events:
    for<X, Y> Game.board[Y][X] -> OnClick<GameMark, X, Y>
```

**Satisfies:** [`Event`](#event).

## OnRightClick

```rlc
cls<Action, UIValue... Args> OnRightClick:
    Args args...
```

Makes an action when you click the widget with the right button. In the
example, a left click selects a unit, and a right click on another unit
shoots at it.

**Example:**

```rl
map simulation_events:
    for<I> Game.units[I] -> Events<
        OnClick<Select<"unit">, I>,
        OnRightClick<GameShoot, Selected<"unit">, I>
    >
```

**Satisfies:** [`Event`](#event).

## Select

```rlc
cls<StringLiteral Name> Select
```

Remembers what you clicked, instead of making an action. The widget gets a
border, and a second click forgets it. `Name` is a name that you choose:
`Selected` with the same name gives its position to an action.

**Example:**

```rl
map simulation_events:
    for<I> Game.units[I] -> OnClick<Select<"unit">, I>

map argument:
    GameHeal.unit -> Selected<"unit">
```

**Satisfies:** [`SelectsValue`](../ui/clicks.md#selectsvalue).

### Functions on Select

```rlc
fun<StringLiteral Name> selection_name(Select<Name> select) -> StringLiteral
```

## OnHover

```rlc
cls<Exactly<Select> S, UIValue... Args> OnHover:
    Args args...
```

Remembers what is under the mouse, without a click. Use it for a `Tooltip`
with the same name.

**Example:**

```rl
map simulation_events:
    for<I> Game.units[I] -> OnHover<Select<"looked">, I>
```

**Satisfies:** [`Event`](#event).

## ActionFrom

```rlc
cls<Function F> ActionFrom
```

Lets a function choose the action of a click. The function takes the game
and the numbers after the `ActionFrom`, and returns the action. In the
example, a click gives a unit all the health it lacks.

The function must not change the game. It only returns the action, and the
interface makes it.

**Example:**

```rl
fun heal_fully(Game game, Int unit) -> GameHeal:
    let action : GameHeal
    action.unit = unit
    action.amount = 10 - game.units[unit].health
    return action

map simulation_events:
    for<I> Game.units[I] -> OnClick<ActionFrom<heal_fully>, I>
```

**Satisfies:** [`FunctionAction`](../ui/clicks.md#functionaction).

### Functions on ActionFrom

```rlc
fun<Function F> action_is_member(ActionFrom<F> action) -> Bool
fun<Function F> action_function(ActionFrom<F> action) -> StringLiteral
```

## Events

```rlc
cls<Event... Handlers> Events:
    Handlers handlers...
```

Puts more than one event on the same widget.

**Example:**

```rl
map simulation_events:
    for<I> Game.units[I] -> Events<
        OnClick<Select<"unit">, I>,
        OnRightClick<GameHeal, I, Constant<1>>
    >
```

**Satisfies:** [`Event`](#event).

## FirstLegal

```rlc
cls<Event... Handlers> FirstLegal:
    Handlers handlers...
```

Tries several events for the same click, in order, and makes the first that
is legal. In the example, a click on a unit shoots at it. If that is not
legal, the click heals it.

**Example:**

```rl
map simulation_events:
    for<I> Game.units[I] -> FirstLegal<
        OnClick<GameShoot, Selected<"unit">, I>,
        OnClick<GameHeal, I, Constant<1>>
    >
```

**Satisfies:** [`Event`](#event).

## events

```rlc
map events -> Event:
    for<T> T -> Events<>
```

What a click does on every widget of a type, wherever it is. Most games use
`simulation_events` instead.

## simulation_events

```rlc
map simulation_events -> Event:
    for<T> T -> Events<>
```

What a click does on a part of the game. In the example, a click on
`board[2][0]` marks that square: `Y` is 2, `X` is 0, and both go to the action.

**Example:**

```rl
map simulation_events:
    for<X, Y> Game.board[Y][X] -> OnClick<GameMark, X, Y>
```

The click goes to the widget that draws that part of the game. See
`Clickable`.

## Functions

```rlc
fun<G, Language L, Action, Args...> add_clicks(
    Emitter<G, L> out,
    OnClick<Action, Args...> event,
    Vector<ResolvedClick> clicks
)
fun<G, A, Action, Args...> add_targets(
    Screen<A> screen,
    G game,
    OnClick<Action, Args...> event
)
fun<G, Language L, Action, Args...> add_clicks(
    Emitter<G, L> out,
    OnRightClick<Action, Args...> event,
    Vector<ResolvedClick> clicks
)
fun<G, A, Action, Args...> add_targets(
    Screen<A> screen,
    G game,
    OnRightClick<Action, Args...> event
)
fun<G, Language L, S, Args...> add_clicks(
    Emitter<G, L> out,
    OnHover<S, Args...> event,
    Vector<ResolvedClick> clicks
)
fun<G, A, S, Args...> add_targets(Screen<A> screen, G game, OnHover<S, Args...> event)
fun<G, Language L, Function F> check_action_function(
    Emitter<G, L> out,
    ActionFrom<F> action,
    Int count
)
```

```rlc
fun<G, A, Function F> returned_action(
    Screen<A> screen,
    G game,
    ActionFrom<F> action,
    ActionNumbers numbers,
    ClickTarget<A> target,
    String effect
) -> String
```

Makes a click play the action that the function returns.

```rlc
fun<G, Language L, Handlers...> add_clicks(
    Emitter<G, L> out,
    Events<Handlers...> event,
    Vector<ResolvedClick> clicks
)
fun<G, A, Handlers...> add_targets(Screen<A> screen, G game, Events<Handlers...> event)
fun<G, Language L, Handlers...> add_clicks(
    Emitter<G, L> out,
    FirstLegal<Handlers...> event,
    Vector<ResolvedClick> clicks
)
```

```rlc
fun<G, A, Handlers...> add_targets(
    Screen<A> screen,
    G game,
    FirstLegal<Handlers...> event
)
```

Keeps one target for each button: the first that is legal, or the last one.

```rlc
fun<A> keep_first_legal(Screen<A> screen, Int start, Int added)
```

Keeps one of the targets after `start` for each button: the first one that is legal,
or the first one when none is. Those from `added` are new.
