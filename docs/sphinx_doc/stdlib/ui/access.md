# ui.access

Interaction state for the text backend. IDs belong to one traversal.

```rlc
import ui.access
```

It also imports [`ui.signatures`](../ui/signatures.md), [`ui.scene`](../ui/scene.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/access.rl)

## TextSelection

```rlc
cls TextSelection:
    String name
    Int index
```

## TextView

```rlc
cls TextView:
    Int seat
    Bool describe
    Vector<TextSelection> selections
    Vector<Int> indices
    Int count
    Int target
    Bool handled
```

### Methods of TextView

```rlc
fun init()
fun selected(StringLiteral name) -> Int
fun choose(StringLiteral name, Int index)
fun offer(String label) -> String
```

## TextArgument

```rlc
trait<G, T> TextArgument:
    fun read_argument(G game, TextView view, T source, Int result) -> Bool
```

## TextTarget

```rlc
trait<G, T> TextTarget:
    fun activate(G game, TextView view, T target, Vector<Int> args, String verb) -> String
```

## TextNumber

```rlc
trait<T> TextNumber:
    fun fill_number(T value, Int n) -> Bool
```

**Satisfied by:** [`BInt`](../bounded_arg.md#bint), `Int`.

## TextEvent

```rlc
trait<G, E> TextEvent:
    fun text_event(G game, TextView view, E event) -> String
```

## Functions

```rlc
fun<G, Int N> read_argument(
    G game,
    TextView view,
    PathIndex<Int, N> source,
    Int result
) -> Bool
fun<G, Int N> read_argument(
    G game,
    TextView view,
    Constant<N> source,
    Int result
) -> Bool
fun<G, StringLiteral Name> read_argument(
    G game,
    TextView view,
    Selected<Name> source,
    Int result
) -> Bool
fun<G, Function F, A, B> read_argument(
    G game,
    TextView view,
    Call<F, A, B> source,
    Int result
) -> Bool
fun<G, A> offer_move(G game, TextView view, A move, String verb) -> String
fun<G, StringLiteral Name> activate(
    G game,
    TextView view,
    Select<Name> target,
    Vector<Int> args,
    String verb
) -> String
fun<G, Function F> activate(
    G game,
    TextView view,
    ActionFrom<F> target,
    Vector<Int> args,
    String verb
) -> String
fun<Int Low, Int High> fill_number(BInt<Low, High> value, Int n) -> Bool
fun fill_number(Int value, Int n) -> Bool
fun<G, A, E> text_binding(G game, TextView view, A move, E event, String verb) -> String
fun<G, A, Args...> text_event(
    G game,
    TextView view,
    OnClick<A, Args...> event
) -> String
fun<G, A, Args...> text_event(
    G game,
    TextView view,
    OnRightClick<A, Args...> event
) -> String
fun<G, E> text_handlers(G game, TextView view, E events) -> String
fun<G, E...> text_event(G game, TextView view, Events<E...> events) -> String
fun<G, C> path_events(G game, TextView view, C path) -> String
fun<G, A> matches_arguments(G game, TextView view, A action) -> Bool
fun<G, K> text_buttons(G game, TextView view, K widget) -> String
```
