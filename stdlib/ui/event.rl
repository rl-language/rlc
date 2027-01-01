# What happens when you click something, or move the mouse over it. `ui.scene`
# imports this.

import ui.ui_value
import ui.clicks
import ui.targets

# What happens on a click or under the mouse, such as `OnClick`. Write one in a rule
# of `simulation_events`, in a `Button` or in a `WithEvents`.
#
# `add_clicks` adds the clicks to a list, from which the interface is generated.
# `add_targets` adds what they do now to the current widget, for `ui.show`. You never
# call them.
#
# The green outline marks an available click.
#
# | Before | After |
# | --- | --- |
# | ![Event before](../../imgs/ui/reference/Event_before.png) | ![Event after](../../imgs/ui/reference/Event_after.png) |
trait<T> Event:
    fun<G, Language L> add_clicks(Emitter<G, L> out, T event, Vector<ResolvedClick> clicks)
    fun<G, A> add_targets(Screen<A> screen, G game, T event)

# Makes an action when you click the widget. After the action come its
# arguments, in order.
#
#     map simulation_events:
#         for<X, Y> Game.board[Y][X] -> OnClick<GameMark, X, Y>
#
# Click the upper right square to mark column 2, row 0.
#
# | Before | After |
# | --- | --- |
# | ![OnClick before](../../imgs/ui/reference/OnClick_before.png) | ![OnClick after](../../imgs/ui/reference/OnClick_after.png) |
cls<Action, UIValue... Args> OnClick:
    Args args...

fun<G, Language L, Action, Args...> add_clicks(Emitter<G, L> out, OnClick<Action, Args...> event, Vector<ResolvedClick> clicks):
    let action : Action
    clicks.append(click_of(out, action, event, 1))

fun<G, A, Action, Args...> add_targets(Screen<A> screen, G game, OnClick<Action, Args...> event):
    let action : Action
    add_target_of(screen, game, action, event, 1)

# Makes an action when you click the widget with the right button. In the
# example, a left click selects a unit, and a right click on another unit
# shoots at it.
#
#     map simulation_events:
#         for<I> Game.units[I] -> Events<
#             OnClick<Select<"unit">, I>,
#             OnRightClick<GameShoot, Selected<"unit">, I>
#         >
#
# Select the first unit and right-click the second to shoot.
#
# | Before | After |
# | --- | --- |
# | ![OnRightClick before](../../imgs/ui/reference/OnRightClick_before.png) | ![OnRightClick after](../../imgs/ui/reference/OnRightClick_after.png) |
cls<Action, UIValue... Args> OnRightClick:
    Args args...

fun<G, Language L, Action, Args...> add_clicks(Emitter<G, L> out, OnRightClick<Action, Args...> event, Vector<ResolvedClick> clicks):
    let action : Action
    clicks.append(click_of(out, action, event, 3))

fun<G, A, Action, Args...> add_targets(Screen<A> screen, G game, OnRightClick<Action, Args...> event):
    let action : Action
    add_target_of(screen, game, action, event, 3)

# Remembers what you clicked, instead of making an action. The widget gets a
# border, and a second click forgets it. `Name` is a name that you choose:
# `Selected` with the same name gives its position to an action.
#
#     map simulation_events:
#         for<I> Game.units[I] -> OnClick<Select<"unit">, I>
#
#     map argument:
#         GameHeal.unit -> Selected<"unit">
#
# Click the second unit to select it.
#
# | Before | After |
# | --- | --- |
# | ![Select before](../../imgs/ui/reference/Select_before.png) | ![Select after](../../imgs/ui/reference/Select_after.png) |
cls<StringLiteral Name> Select:
    Bool unused

fun<StringLiteral Name> selection_name(Select<Name> select) -> StringLiteral:
    return Name

# Remembers what is under the mouse, without a click. Use it for a `Tooltip`
# with the same name.
#
#     map simulation_events:
#         for<I> Game.units[I] -> OnHover<Select<"looked">, I>
#
# Hover over the first unit to reveal its health.
#
# | Before | After |
# | --- | --- |
# | ![OnHover before](../../imgs/ui/reference/OnHover_before.png) | ![OnHover after](../../imgs/ui/reference/OnHover_after.png) |
cls<Exactly<Select> S, UIValue... Args> OnHover:
    Args args...

fun<G, Language L, S, Args...> add_clicks(Emitter<G, L> out, OnHover<S, Args...> event, Vector<ResolvedClick> clicks):
    let selection : S
    clicks.append(click_of(out, selection, event, 0))

fun<G, A, S, Args...> add_targets(Screen<A> screen, G game, OnHover<S, Args...> event):
    let selection : S
    add_target_of(screen, game, selection, event, 0)

# Lets a function choose the action of a click. The function takes the game
# and the numbers after the `ActionFrom`, and returns the action. In the
# example, a click gives a unit all the health it lacks.
#
# The function must not change the game. It only returns the action, and the
# interface makes it.
#
#     fun heal_fully(Game game, Int unit) -> GameHeal:
#         let action : GameHeal
#         action.unit = unit
#         action.amount = 10 - game.units[unit].health
#         return action
#
#     map simulation_events:
#         for<I> Game.units[I] -> OnClick<ActionFrom<heal_fully>, I>
#
# Click the first unit to restore full health.
#
# | Before | After |
# | --- | --- |
# | ![ActionFrom before](../../imgs/ui/reference/ActionFrom_before.png) | ![ActionFrom after](../../imgs/ui/reference/ActionFrom_after.png) |
cls<Function F> ActionFrom:
    Bool unused

fun<Function F> action_is_member(ActionFrom<F> action) -> Bool:
    return function_is_member(F)

fun<Function F> action_function(ActionFrom<F> action) -> StringLiteral:
    return function_name(F)

fun<G, Language L, Function F> check_action_function(Emitter<G, L> out, ActionFrom<F> action, Int count):
    if !returns_action(F, G) or arity_after_game(F, G) != count:
        signature_error(out, out.event_location, function_name(F), type_name(G), "an action", count)

# Makes a click play the action that the function returns.
fun<G, A, Function F> returned_action(Screen<A> screen, G game, ActionFrom<F> action, ActionNumbers numbers, ClickTarget<A> target, String effect) -> String:
    let function : Signature<F>
    let move : function_result(F)
    if call_with_game(function, game, numbers, screen.viewer, move):
        play_with(screen, game, target, move)
        if screen.described:
            return action_text(move)
    return effect

# Puts more than one event on the same widget.
#
#     map simulation_events:
#         for<I> Game.units[I] -> Events<
#             OnClick<Select<"unit">, I>,
#             OnRightClick<GameHeal, I, Constant<1>>
#         >
#
# Select the first unit and right-click the second to heal it.
#
# | Before | After |
# | --- | --- |
# | ![Events before](../../imgs/ui/reference/Events_before.png) | ![Events after](../../imgs/ui/reference/Events_after.png) |
cls<Event... Handlers> Events:
    Handlers handlers...

fun<G, Language L, Handlers...> add_clicks(Emitter<G, L> out, Events<Handlers...> event, Vector<ResolvedClick> clicks):
    for name, handler of event:
        if handler is Event:
            add_clicks(out, handler, clicks)

fun<G, A, Handlers...> add_targets(Screen<A> screen, G game, Events<Handlers...> event):
    for handler of event:
        if handler is Event:
            add_targets(screen, game, handler)

# Tries several events for the same click, in order, and makes the first that
# is legal. In the example, a click on a unit shoots at it. If that is not
# legal, the click heals it.
#
#     map simulation_events:
#         for<I> Game.units[I] -> FirstLegal<
#             OnClick<GameShoot, Selected<"unit">, I>,
#             OnClick<GameHeal, I, Constant<1>>
#         >
#
# With no shooter selected, the first legal click heals instead.
#
# | Before | After |
# | --- | --- |
# | ![FirstLegal before](../../imgs/ui/reference/FirstLegal_before.png) | ![FirstLegal after](../../imgs/ui/reference/FirstLegal_after.png) |
cls<Event... Handlers> FirstLegal:
    Handlers handlers...

fun<G, Language L, Handlers...> add_clicks(Emitter<G, L> out, FirstLegal<Handlers...> event, Vector<ResolvedClick> clicks):
    let start = clicks.size()
    for name, handler of event:
        if handler is Event:
            let i = clicks.size()
            add_clicks(out, handler, clicks)
            while i < clicks.size():
                let j = start
                while j < i:
                    if clicks.get(j).button == clicks.get(i).button:
                        clicks.get(i).alternative = true
                    j = j + 1
                i = i + 1

# Keeps one target for each button: the first that is legal, or the last one.
fun<G, A, Handlers...> add_targets(Screen<A> screen, G game, FirstLegal<Handlers...> event):
    let start = screen.targets.size()
    for handler of event:
        if handler is Event:
            let added = screen.targets.size()
            add_targets(screen, game, handler)
            keep_first_legal(screen, start, added)

# Keeps one of the targets after `start` for each button: the first one that is legal,
# or the first one when none is. Those from `added` are new.
fun<A> keep_first_legal(Screen<A> screen, Int start, Int added):
    let i = added
    while i < screen.targets.size():
        let j = start
        while screen.targets.get(j).button != screen.targets.get(i).button:
            j = j + 1
        if j == i:
            i = i + 1
        else:
            if !screen.targets.get(j).legal:
                screen.targets.get(j) = screen.targets.get(i)
                if screen.described:
                    screen.effects.get(j) = screen.effects.get(i)
            screen.targets.erase(i)
            if screen.described:
                screen.effects.erase(i)
                screen.target_rules.erase(i)

# What a click does on every widget of a type, wherever it is. Most games use
# `simulation_events` instead.
#
# The green outline marks an available click.
#
# | Before | After |
# | --- | --- |
# | ![events before](../../imgs/ui/reference/events_function_before.png) | ![events after](../../imgs/ui/reference/events_function_after.png) |
map events -> Event:
    for<T> T -> Events<>

# What a click does on a part of the game. In the example, a click on
# `board[2][0]` marks that square: `Y` is 2, `X` is 0, and both go to the action.
#
#     map simulation_events:
#         for<X, Y> Game.board[Y][X] -> OnClick<GameMark, X, Y>
#
# Click the upper right square to mark column 2, row 0.
#
# | Before | After |
# | --- | --- |
# | ![simulation_events before](../../imgs/ui/reference/simulation_events_before.png) | ![simulation_events after](../../imgs/ui/reference/simulation_events_after.png) |
#
# The click goes to the widget that draws that part of the game. See
# `Clickable`.
map simulation_events -> Event:
    for<T> T -> Events<>
