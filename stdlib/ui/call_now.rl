# Calls the functions that a scene names, for `ui.show`. The generated interfaces
# call them by name instead.
#
# A template can only call a function with the right number of arguments, so there
# is an overload for each number.

import ui.screen
import ui.signatures

# The function F, to pass it to the ones below.
cls<Function F> Signature:
    Bool unused

# The types that a function takes.
cls<Inputs...> Takes:
    Bool unused

fun inputs_of(type F) -> type:
    return Takes<function_inputs(F)...>

# The types of a function that takes an X, and then numbers. `call_now` writes in
# `result` what the function returns. It returns false when the precondition of
# the function does not hold.
trait<X, T> TakesFirst:
    fun<Function F, R> call_now(Signature<F> function, T inputs, X about, ActionNumbers numbers, R result) -> Bool

fun<X, Function F, R> call_now(Signature<F> function, Takes<X> inputs, X about, ActionNumbers numbers, R result) -> Bool:
    if numbers.size() != 0:
        return false
    if can F(about):
        result = F(about)
        return true
    return false

fun<X, Function F, R> call_now(Signature<F> function, Takes<X, Int> inputs, X about, ActionNumbers numbers, R result) -> Bool:
    if numbers.size() != 1:
        return false
    if can F(about, numbers.get(0)):
        result = F(about, numbers.get(0))
        return true
    return false

fun<X, Function F, R> call_now(Signature<F> function, Takes<X, Int, Int> inputs, X about, ActionNumbers numbers, R result) -> Bool:
    if numbers.size() != 2:
        return false
    if can F(about, numbers.get(0), numbers.get(1)):
        result = F(about, numbers.get(0), numbers.get(1))
        return true
    return false

fun<X, Function F, R> call_now(Signature<F> function, Takes<X, Int, Int, Int> inputs, X about, ActionNumbers numbers, R result) -> Bool:
    if numbers.size() != 3:
        return false
    if can F(about, numbers.get(0), numbers.get(1), numbers.get(2)):
        result = F(about, numbers.get(0), numbers.get(1), numbers.get(2))
        return true
    return false

fun<X, Function F, R> call_now(Signature<F> function, Takes<X, Int, Int, Int, Int> inputs, X about, ActionNumbers numbers, R result) -> Bool:
    if numbers.size() != 4:
        return false
    if can F(about, numbers.get(0), numbers.get(1), numbers.get(2), numbers.get(3)):
        result = F(about, numbers.get(0), numbers.get(1), numbers.get(2), numbers.get(3))
        return true
    return false

fun<X, Function F, R> call_now(Signature<F> function, Takes<X, Int, Int, Int, Int, Int> inputs, X about, ActionNumbers numbers, R result) -> Bool:
    if numbers.size() != 5:
        return false
    if can F(about, numbers.get(0), numbers.get(1), numbers.get(2), numbers.get(3), numbers.get(4)):
        result = F(about, numbers.get(0), numbers.get(1), numbers.get(2), numbers.get(3), numbers.get(4))
        return true
    return false

# Calls F with the game and some numbers, and with the viewer after them when it
# takes one more.
fun<G, Function F, R> call_with_game(Signature<F> function, G game, ActionNumbers numbers, Int viewer, R result) -> Bool:
    let inputs : inputs_of(F)
    let given = numbers
    if arity_after_game(F, G) == numbers.size() + 1:
        given.append(viewer)
    if inputs is TakesFirst<G>:
        return call_now(function, inputs, game, given, result)
    return false

# Calls F with the value that is shown or with the whole game, as `asks_about`
# says, and with the viewer when it takes one.
fun<G, V, Function F, R> call_about(Signature<F> function, G game, V value, Int viewer, R result) -> Bool:
    let inputs : inputs_of(F)
    let given : ActionNumbers
    if asks_viewer(F):
        given.append(viewer)
    if inputs is TakesFirst<V>:
        return call_now(function, inputs, value, given, result)
    if inputs is TakesFirst<G>:
        return call_now(function, inputs, game, given, result)
    return false
