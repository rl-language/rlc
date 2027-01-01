# The numbers that a click passes to an action, such as the position of the
# square that was clicked. `ui.scene` imports this.

import ui.call_now
import ui.emitter
import ui.screen
import ui.signatures

# A number that you pass to an action or to a function: a `Constant`, the
# position of what was clicked, or what is `Selected`.
#
# `value_code` returns the text that computes the number in the generated
# interface. In Python:
#
# - `Constant<1>` gives `1`
# - the I of `for<I> Game.units[I]` gives `self.indices[0]`
# - `Add<I, Constant<1>>` gives `self.indices[0] + 1`
# - `Selected<"unit">` gives `selected(state, "unit")`
#
# A click on a unit with `OnClick<GameHeal, I, Constant<1>>` then runs
# `unit = self.indices[0]` and `amount = 1`.
#
# `value_now` returns the number itself, for `ui.show`.
#
# You only write these to add a kind of number of your own. The one in the example
# is the double of another number.
#
#     cls<UIValue A> Double:
#         A number
#
#     fun<G, Language L, A> value_code(Emitter<G, L> out, Double<A> value) -> ValueCode:
#         let number = given_code(out, value.number)
#         number.code = "2 * ("s + number.code + ")"s
#         return number
#
#     fun<G, S, A> value_now(Screen<S> screen, G game, Double<A> value) -> GivenNumber:
#         let given = any_value_now(screen, game, value.number)
#         given.number = 2 * given.number
#         return given
#
# Pass twice one as the amount to heal.
#
# | Before | After |
# | --- | --- |
# | ![UIValue before](../../imgs/ui/reference/UIValue_before.png) | ![UIValue after](../../imgs/ui/reference/UIValue_after.png) |
trait<T> UIValue:
    fun<G, Language L> value_code(Emitter<G, L> out, T value) -> ValueCode
    fun<G, S> value_now(Screen<S> screen, G game, T value) -> GivenNumber

# Returns a number that always has a value.
fun<G, Language L> known_code(Emitter<G, L> out, String code) -> ValueCode:
    let result : ValueCode
    result.code = code
    return result

# Returns a number that has no value at times.
fun<G, Language L> optional_code(Emitter<G, L> out, String code) -> ValueCode:
    let result : ValueCode
    result.code = code
    result.optional = true
    return result

# Returns how the interface computes a value, whose type is a `UIValue`.
fun<G, Language L, V> any_code(Emitter<G, L> out, V value) -> ValueCode:
    let result : ValueCode
    if value is UIValue:
        result = value_code(out, value)
    return result

# As `any_code`, for a value that is not that of a button.
fun<G, Language L, V> given_code(Emitter<G, L> out, V value) -> ValueCode:
    let result = any_code(out, value)
    if result.own:
        error_at(out.event_location, "OwnValue is the value of a button, so it must be alone in a rule of argument"s)
    return result

# Returns the number that a value has now, whose type is a `UIValue`.
fun<G, S, V> any_value_now(Screen<S> screen, G game, V value) -> GivenNumber:
    let given : GivenNumber
    if value is UIValue:
        given = value_now(screen, game, value)
    return given

# Always the same number. For a `Bool` write 0 or 1, and for an enum the
# position of the value.
#
#     map simulation_events:
#         for<I> Game.units[I] -> OnClick<GameHeal, I, Constant<1>>
#
# Heal the clicked unit by one.
#
# | Before | After |
# | --- | --- |
# | ![Constant before](../../imgs/ui/reference/Constant_before.png) | ![Constant after](../../imgs/ui/reference/Constant_after.png) |
cls<Int N> Constant:
    Bool unused

fun<G, Language L, Int N> value_code(Emitter<G, L> out, Constant<N> value) -> ValueCode:
    return known_code(out, to_string(N))

fun<G, S, Int N> value_now(Screen<S> screen, G game, Constant<N> value) -> GivenNumber:
    return known_number(N)

# The position of an element in its list, starting from 0. You do not write
# it: `for<I>` makes it, and `I` is its name. `N` is 0 for the outermost list,
# so in the example `Y` is `PathIndex<Int, 0>` and `X` is `PathIndex<Int, 1>`.
#
#     map simulation_events:
#         for<X, Y> Game.board[Y][X] -> OnClick<GameMark, X, Y>
#
# Click the upper right square to mark column 2, row 0.
#
# | Before | After |
# | --- | --- |
# | ![PathIndex before](../../imgs/ui/reference/PathIndex_before.png) | ![PathIndex after](../../imgs/ui/reference/PathIndex_after.png) |
cls<T, Int N> PathIndex:
    Bool unused

fun<G, Language L, Int N> value_code(Emitter<G, L> out, PathIndex<Int, N> value) -> ValueCode:
    return known_code(out, index_code(out, N))

fun<G, S, Int N> value_now(Screen<S> screen, G game, PathIndex<Int, N> value) -> GivenNumber:
    if N < screen.indices.size():
        return known_number(screen.indices.get(N))
    let missing : GivenNumber
    return missing

# A field of the clicked element. Use it when the action needs something other
# than the position. In the example, `pick` gets the `id` of the unit.
#
#     map simulation_events:
#         for<I> Game.units[I] -> OnClick<GamePick, Get<I, Unit.id>>
#
# Click the second unit to read its ID, 8.
#
# | Before | After |
# | --- | --- |
# | ![Get before](../../imgs/ui/reference/Get_before.png) | ![Get after](../../imgs/ui/reference/Get_after.png) |
cls<Exactly<PathIndex> I, Q> Get:
    I index

fun<G, Language L, Int N, Q> value_code(Emitter<G, L> out, Get<PathIndex<Int, N>, Q> value) -> ValueCode:
    if N >= out.elements.size():
        error_at(out.event_location, "Get reads an element of a collection that is not around the widget"s)
    let selector : Q
    let name = field_step(selector, out.event_location)
    if !contains(out, out.element_fields.get(N), field_key(selector)):
        error_at(out.event_location, "expected an Int or BInt field named "s + s(name) + " on the element of the path"s)
    if out.elements.get(N).size() == 0:
        error_at(out.event_location, "Get cannot read an element of a list in an action or in an animation"s)
    return known_code(out, "as_number("s + out.elements.get(N) + "."s + member_name(out, name) + ")"s)

fun<G, S, Int N, Q> value_now(Screen<S> screen, G game, Get<PathIndex<Int, N>, Q> value) -> GivenNumber:
    let missing : GivenNumber
    let selector : Q
    let wanted = type_name(Q)
    for element in screen.elements:
        if element.depth == N and same_text(element.field, wanted):
            return known_number(element.number)
    return missing

# The sum of two numbers. In the example, the units are counted from 1.
#
#     map simulation_events:
#         for<I> Game.units[I] -> OnClick<GamePick, Add<I, Constant<1>>>
#
# Click the second unit to add one to index 1.
#
# | Before | After |
# | --- | --- |
# | ![Add before](../../imgs/ui/reference/Add_before.png) | ![Add after](../../imgs/ui/reference/Add_after.png) |
cls<UIValue A, UIValue B> Add:
    A left
    B right

fun<G, Language L, A, B> value_code(Emitter<G, L> out, Add<A, B> value) -> ValueCode:
    let left = given_code(out, value.left)
    let right = given_code(out, value.right)
    if left.optional or right.optional:
        error_at(out.event_location, "Selected and Call cannot be added to other arguments"s)
    return known_code(out, left.code + " + "s + right.code)

fun<G, S, A, B> value_now(Screen<S> screen, G game, Add<A, B> value) -> GivenNumber:
    let left = any_value_now(screen, game, value.left)
    let right = any_value_now(screen, game, value.right)
    let sum : GivenNumber
    sum.known = left.known and right.known
    sum.number = left.number + right.number
    return sum

# What the player selected with a `Select` of the same name. While nothing is
# selected, the action is not legal.
#
#     map argument:
#         GameHeal.unit -> Selected<"unit">
#
#     map simulation_events:
#         for<I> Game.units[I] -> OnClick<Select<"unit">, I>
#
# Click the second unit to select it.
#
# | Before | After |
# | --- | --- |
# | ![Selected before](../../imgs/ui/reference/Selected_before.png) | ![Selected after](../../imgs/ui/reference/Selected_after.png) |
cls<StringLiteral Name> Selected:
    Bool unused

fun<G, Language L, StringLiteral Name> value_code(Emitter<G, L> out, Selected<Name> value) -> ValueCode:
    return optional_code(out, "selected(state, "s + quoted(out, Name) + ")"s)

fun<G, S, StringLiteral Name> value_now(Screen<S> screen, G game, Selected<Name> value) -> GivenNumber:
    return screen.selected(Name)

# A value that is what is selected, and nothing else.
#
# Click the second unit to select it.
#
# | Before | After |
# | --- | --- |
# | ![NamesSelection before](../../imgs/ui/reference/NamesSelection_before.png) | ![NamesSelection after](../../imgs/ui/reference/NamesSelection_after.png) |
trait<T> NamesSelection:
    fun selected_name(T value) -> StringLiteral

fun<StringLiteral Name> selected_name(Selected<Name> value) -> StringLiteral:
    return Name

# What a function returns. The function takes the game and the numbers after
# it, and returns an `Int`. In the example, a click gives a unit all the
# health it lacks.
#
# If the function has a precondition, the click does nothing while it is
# false.
#
#     fun missing_health(Game game, Int unit) -> Int:
#         return 10 - game.units[unit].health
#
#     map simulation_events:
#         for<I> Game.units[I] -> OnClick<GameHeal, I, Call<missing_health, I>>
#
# Calculate how much health the middle unit needs.
#
# | Before | After |
# | --- | --- |
# | ![Call before](../../imgs/ui/reference/Call_before.png) | ![Call after](../../imgs/ui/reference/Call_after.png) |
cls<Function F, UIValue... Args> Call:
    Args args...

fun<G, Language L, Function F, Args...> value_code(Emitter<G, L> out, Call<F, Args...> value) -> ValueCode:
    let arguments : Vector<String>
    for name, given of value:
        arguments.append(given_code(out, given).code)
    if call_arity(F, G) != arguments.size():
        signature_error(out, out.event_location, function_name(F), type_name(G), "Int", arguments.size())
    return optional_code(out, call_code(out, function_name(F), function_is_member(F), arguments))

fun<G, S, Function F, Args...> value_now(Screen<S> screen, G game, Call<F, Args...> value) -> GivenNumber:
    let missing : GivenNumber
    let numbers : ActionNumbers
    for argument of value:
        let given = any_value_now(screen, game, argument)
        if !given.known:
            return missing
        numbers.append(given.number)
    let function : Signature<F>
    let result : function_result(F)
    if result is Int:
        if call_with_game(function, game, numbers, screen.viewer, result):
            return known_number(result)
    return missing

# ---- the arguments of buttons

# Makes a button for each value of an argument. An argument without a rule
# already does this. You only need it to undo a more general rule: in the
# example, arguments of type `Paint` are always 0, except the one of
# `GamePaint`.
#
#     map argument:
#         Paint -> Constant<0>
#         GamePaint.color -> OwnValue
#
# Give each paint color its own button.
#
# | Before | After |
# | --- | --- |
# | ![OwnValue before](../../imgs/ui/reference/OwnValue_before.png) | ![OwnValue after](../../imgs/ui/reference/OwnValue_after.png) |
cls OwnValue:
    Bool unused

fun<G, Language L> value_code(Emitter<G, L> out, OwnValue value) -> ValueCode:
    let result : ValueCode
    result.own = true
    return result

fun<G, S> value_now(Screen<S> screen, G game, OwnValue value) -> GivenNumber:
    let given : GivenNumber
    given.own = true
    return given

# Where a button takes the arguments of an action from. Write a rule for one
# argument, or for every argument of a type. An argument without a rule gets a
# button for each of its values. `ActionSpots` uses these rules too.
#
#     map argument:
#         Paint -> Constant<0>
#         GameHeal.unit -> Selected<"unit">
#         GameHeal.amount -> Constant<1>
#
# Selecting a unit supplies the missing argument and enables Heal.
#
# | Before | After |
# | --- | --- |
# | ![argument before](../../imgs/ui/reference/argument_before.png) | ![argument after](../../imgs/ui/reference/argument_after.png) |
#
# If an argument is a class, write a rule for each of its fields, such as
# `GameMove.position.x`.
map argument -> UIValue:
    for<T> T -> OwnValue

# Names for the values of an argument, starting from the smallest. The rules
# of `value_titles` give them.
#
# Replace the enum names with custom button titles.
#
# | Before | After |
# | --- | --- |
# | ![Titles before](../../imgs/ui/reference/Titles_before.png) | ![Titles after](../../imgs/ui/reference/Titles_after.png) |
cls<Int Count, StringLiteral[Count] Names> Titles:
    Vector<String> names

    fun init():
        self.names.init()
        let i = 0
        while i < Count:
            self.names.append(s(Names[i]))
            i = i + 1

# The names of the values of an argument, on the buttons. Write a rule for one
# argument, or for every argument of a type. Without a rule, you see the name of
# an enum value, "no" and "yes" for a `Bool`, and the number for a `BInt`.
#
#     map value_titles:
#         GamePaint.color -> Titles<["warm", "cold"]>
#
# Replace the enum names with custom button titles.
#
# | Before | After |
# | --- | --- |
# | ![value_titles before](../../imgs/ui/reference/value_titles_before.png) | ![value_titles after](../../imgs/ui/reference/value_titles_after.png) |
map value_titles -> Exactly<Titles>:
    for<T> T -> Titles<[]>
