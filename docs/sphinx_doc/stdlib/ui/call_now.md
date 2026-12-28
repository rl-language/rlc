# ui.call_now

Calls the functions that a scene names, for `ui.show`. The generated interfaces
call them by name instead.

A template can only call a function with the right number of arguments, so there
is an overload for each number.

```rlc
import ui.call_now
```

It also imports [`collections.vector`](../collections/vector.md), [`ui.signatures`](../ui/signatures.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/call_now.rl)

## Signature

```rlc
cls<Function F> Signature
```

The function F, to pass it to the ones below.

### Functions on Signature

```rlc
fun<X, Function F, R> call_now(
    Signature<F> function,
    Takes<X> inputs,
    X about,
    Vector<Int> numbers,
    R result
) -> Bool
fun<X, Function F, R> call_now(
    Signature<F> function,
    Takes<X, Int> inputs,
    X about,
    Vector<Int> numbers,
    R result
) -> Bool
fun<X, Function F, R> call_now(
    Signature<F> function,
    Takes<X, Int, Int> inputs,
    X about,
    Vector<Int> numbers,
    R result
) -> Bool
fun<X, Function F, R> call_now(
    Signature<F> function,
    Takes<X, Int, Int, Int> inputs,
    X about,
    Vector<Int> numbers,
    R result
) -> Bool
fun<X, Function F, R> call_now(
    Signature<F> function,
    Takes<X, Int, Int, Int, Int> inputs,
    X about,
    Vector<Int> numbers,
    R result
) -> Bool
fun<X, Function F, R> call_now(
    Signature<F> function,
    Takes<X, Int, Int, Int, Int, Int> inputs,
    X about,
    Vector<Int> numbers,
    R result
) -> Bool
```

```rlc
fun<G, Function F, R> call_with_game(
    Signature<F> function,
    G game,
    Vector<Int> numbers,
    Int viewer,
    R result
) -> Bool
```

Calls F with the game and some numbers, and with the viewer after them when it
takes one more.

```rlc
fun<G, V, Function F, R> call_about(
    Signature<F> function,
    G game,
    V value,
    Int viewer,
    R result
) -> Bool
```

Calls F with the value that is shown or with the whole game, as `asks_about`
says, and with the viewer when it takes one.

## Takes

```rlc
cls<Inputs...> Takes
```

The types that a function takes.

## TakesFirst

```rlc
trait<X, T> TakesFirst:
    fun<Function F, R> call_now(Signature<F> function, T inputs, X about, Vector<Int> numbers, R result) -> Bool
```

The types of a function that takes an X, and then numbers. `call_now` writes in
`result` what the function returns. It returns false when the precondition of
the function does not hold.

## Functions

```rlc
fun inputs_of(type F) -> type
```
