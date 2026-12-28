# What happens when you click something, or move the mouse over it. `ui.scene`
# imports this.

import ui.ui_value
import ui.clicks

# What happens on a click or under the mouse, such as `OnClick`. Write one in a rule
# of `simulation_events`, in a `Button` or in a `WithEvents`.
#
# `add_clicks` adds the clicks to a list, from which the interface is generated.
# You never call it.
trait<T> Event:
    fun<G, Language L> add_clicks(Emitter<G, L> out, T event, Vector<ResolvedClick> clicks)

# Makes an action when you click the widget. After the action come its
# arguments, in order.
#
#     map simulation_events:
#         for<X, Y> Game.board[Y][X] -> OnClick<GameMark, X, Y>
cls<Action, UIValue... Args> OnClick:
    Args args...

fun<G, Language L, Action, Args...> add_clicks(Emitter<G, L> out, OnClick<Action, Args...> event, Vector<ResolvedClick> clicks):
    let action : Action
    clicks.append(click_of(out, action, event, 1))

# Makes an action when you click the widget with the right button. In the
# example, a left click selects a unit, and a right click on another unit
# shoots at it.
#
#     map simulation_events:
#         for<I> Game.units[I] -> Events<
#             OnClick<Select<"unit">, I>,
#             OnRightClick<GameShoot, Selected<"unit">, I>
#         >
cls<Action, UIValue... Args> OnRightClick:
    Args args...

fun<G, Language L, Action, Args...> add_clicks(Emitter<G, L> out, OnRightClick<Action, Args...> event, Vector<ResolvedClick> clicks):
    let action : Action
    clicks.append(click_of(out, action, event, 3))

# Remembers what you clicked, instead of making an action. The widget gets a
# border, and a second click forgets it. `Name` is a name that you choose:
# `Selected` with the same name gives its position to an action.
#
#     map simulation_events:
#         for<I> Game.units[I] -> OnClick<Select<"unit">, I>
#
#     map argument:
#         GameHeal.unit -> Selected<"unit">
cls<StringLiteral Name> Select:
    Bool unused

fun<StringLiteral Name> selection_name(Select<Name> select) -> StringLiteral:
    return Name

# Remembers what is under the mouse, without a click. Use it for a `Tooltip`
# with the same name.
#
#     map simulation_events:
#         for<I> Game.units[I] -> OnHover<Select<"looked">, I>
cls<Exactly<Select> S, UIValue... Args> OnHover:
    Args args...

fun<G, Language L, S, Args...> add_clicks(Emitter<G, L> out, OnHover<S, Args...> event, Vector<ResolvedClick> clicks):
    let selection : S
    clicks.append(click_of(out, selection, event, 0))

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
cls<Function F> ActionFrom:
    Bool unused

fun<Function F> action_is_member(ActionFrom<F> action) -> Bool:
    return function_is_member(F)

fun<Function F> action_function(ActionFrom<F> action) -> StringLiteral:
    return function_name(F)

fun<G, Language L, Function F> check_action_function(Emitter<G, L> out, ActionFrom<F> action, Int count):
    if !returns_action(F, G) or arity_after_game(F, G) != count:
        signature_error(out, out.event_location, function_name(F), type_name(G), "an action", count)

# Puts more than one event on the same widget.
#
#     map simulation_events:
#         for<I> Game.units[I] -> Events<
#             OnClick<Select<"unit">, I>,
#             OnRightClick<GameHeal, I, Constant<1>>
#         >
cls<Event... Handlers> Events:
    Handlers handlers...

fun<G, Language L, Handlers...> add_clicks(Emitter<G, L> out, Events<Handlers...> event, Vector<ResolvedClick> clicks):
    for name, handler of event:
        if handler is Event:
            add_clicks(out, handler, clicks)

# Tries several events for the same click, in order, and makes the first that
# is legal. In the example, a click on a unit shoots at it. If that is not
# legal, the click heals it.
#
#     map simulation_events:
#         for<I> Game.units[I] -> FirstLegal<
#             OnClick<GameShoot, Selected<"unit">, I>,
#             OnClick<GameHeal, I, Constant<1>>
#         >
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

# What a click does on every widget of a type, wherever it is. Most games use
# `simulation_events` instead.
map events -> Event:
    for<T> T -> Events<>

# What a click does on a part of the game. In the example, a click on
# `board[2][0]` marks that square: `Y` is 2, `X` is 0, and both go to the action.
#
#     map simulation_events:
#         for<X, Y> Game.board[Y][X] -> OnClick<GameMark, X, Y>
#
# The click goes to the widget that draws that part of the game. See
# `Clickable`.
map simulation_events -> Event:
    for<T> T -> Events<>
