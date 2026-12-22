# bindings.rl

## Class ArgumentBounds

### Fields
- `Bool bounded`
- `Int low`
- `Int high`
- `Bool boolean`

## Class BindingTerm

```text
 Addition is flattened to a sum of constants, indices and field reads.
```

### Fields
- `Bool path_index`
- `Int position`
- `Int constant`
- `StringLiteral field`
- `StringLiteral selection`

## Class BindingExpression

### Fields
- `Vector<BindingTerm> terms`

## Class ResolvedClick

### Fields
- `Int button`
- `StringLiteral name`
- `Bool callback`
- `Bool select`
- `Vector<BindingExpression> arguments`
- `Vector<ArgumentBounds> bounds`
- `Vector<String> fields`
- `StringLiteral location`

## Class UIScopeCallback

### Fields
- `StringLiteral name`
- `Int arity`

## Class EventMatch

### Fields
- `StringLiteral location`
- `StringLiteral simulation`
- `Bool found`
- `StringLiteral first`

## Class UIScope

### Fields
- `Vector<EventMatch> matches`
- `Vector<String> names`
- `Vector<Vector<String>> fields`
- `Bool interactive`
- `Vector<UIScopeCallback> callbacks`
- `StringLiteral scene_location`
- `StringLiteral event_location`

## Class Cursor

```text
 Layout nodes forward the cursor unchanged. Simulation fields and
 collection elements advance the path independently of pending handlers.
```

### Fields
- `C path`
- `P handlers`

## Class FieldPaths

### Fields
- `Paths... paths`

## Class PendingEvents

```text
 The first field is the newest simulation rule. Older rules follow it in
 reverse stack order. Only the matching metadata needs runtime storage.
```

### Fields
- `E newest`
- `Older... previous`

## Free Functions

- **Function**: `index_name<Name : StringLiteral>(Index<Name> index) -> StringLiteral`
- **Function**: `lookup_index<G>(UIScope<G> scope, StringLiteral name) -> Int`
- **Function**: `number_fields<T>(T element) -> Vector<String>`

```text
 The Int and BInt fields of element, which Get can read.
```

- **Function**: `bind_indices<K, G, T>(K kind, UIScope<G> scope, Int limit, T element)`
- **Function**: `unbind_indices<G>(UIScope<G> scope, Int start)`
- **Function**: `ui_bounds<Lo : Int, Hi : Int>(BInt<Lo, Hi> value) -> ArgumentBounds`
- **Function**: `callback_name<F : Function>(Callback<F> callback) -> StringLiteral`
- **Function**: `check_callback<G, F : Function>(UIScope<G> scope, Callback<F> callback, Int count)`
- **Function**: `require_index<G>(UIScope<G> scope, StringLiteral name, StringLiteral action) -> Int`
- **Function**: `resolve_argument<G, T>(UIScope<G> scope, StringLiteral action, T arg, BindingExpression expr)`
- **Function**: `append_term<G, Name : StringLiteral>(UIScope<G> scope, StringLiteral action, Index<Name> arg, BindingExpression expr)`
- **Function**: `append_term<G, N : Int>(UIScope<G> scope, StringLiteral action, PathIndex<Int, N> arg, BindingExpression expr)`
- **Function**: `append_term<G, N : Int>(UIScope<G> scope, StringLiteral action, Constant<N> arg, BindingExpression expr)`
- **Function**: `append_term<G, L, R>(UIScope<G> scope, StringLiteral action, Add<L, R> arg, BindingExpression expr)`
- **Function**: `append_term<G, Name : StringLiteral>(UIScope<G> scope, StringLiteral action, Selected<Name> arg, BindingExpression expr)`
- **Function**: `path_position<N : Int>(PathIndex<Int, N> index) -> Int`
- **Function**: `append_term<G, I, Name : StringLiteral>(UIScope<G> scope, StringLiteral action, Get<I, Name> arg, BindingExpression expr)`
- **Function**: `selection_name<Name : StringLiteral>(Select<Name> select) -> StringLiteral`
- **Function**: `resolve_click<G, A, E>(UIScope<G> scope, A action, E event, Int button) -> ResolvedClick`
- **Function**: `resolve_click<G, A, E>(UIScope<G> scope, A action, E event, Int button, Int missing) -> ResolvedClick`

```text
 The click of event, whose last missing arguments the caller appends to
 the arguments of the result, as a generator that makes one widget for
 each value of an argument does.
```

- **Function**: `constant_argument(Int value) -> BindingExpression`

```text
 an argument that is the constant value, for resolve_click with missing
 arguments
```

- **Function**: `collect_events<G, E>(UIScope<G> scope, E handler, Vector<ResolvedClick> out)`
- **Function**: `resolve_event<G, A, Args>(UIScope<G> scope, OnClick<A, Args...> handler, Vector<ResolvedClick> out)`
- **Function**: `resolve_event<G, A, Args>(UIScope<G> scope, OnRightClick<A, Args...> handler, Vector<ResolvedClick> out)`
- **Function**: `resolve_event<G, Handlers>(UIScope<G> scope, Events<Handlers...> group, Vector<ResolvedClick> out)`
- **Function**: `at_field<C, P, F>(Cursor<C, P> cursor, F path) -> Cursor<F, P>`
- **Function**: `enter_simulation<G, V, T>(UIScope<G> scope, V path, T value)`
- **Function**: `leave_simulation<G, V>(UIScope<G> scope, V value)`
- **Function**: `append_events<G, E>(UIScope<G> scope, E handlers, Vector<ResolvedClick> clicks)`
- **Function**: `resolve_events<G, E>(UIScope<G> scope, E handlers) -> Vector<ResolvedClick>`
- **Function**: `append_inline<G, Title : StringLiteral, H>(UIScope<G> scope, Button<Title, H...> kind, Vector<ResolvedClick> clicks)`
- **Function**: `append_inline<G, K, H>(UIScope<G> scope, WithEvents<K, H...> kind, Vector<ResolvedClick> clicks)`
- **Function**: `kind_events<G, K, P>(UIScope<G> scope, K kind, P pending) -> Vector<ResolvedClick>`
- **Function**: `kind_events<G, K>(UIScope<G> scope, K kind) -> Vector<ResolvedClick>`

## Traits

## Trait UIIndex

- **Function**: `index_name(T index) -> StringLiteral`

## Trait UIBounded

- **Function**: `ui_bounds(T value) -> ArgumentBounds`

## Trait UICallback

- **Function**: `check_callback(UIScope<G> scope, T callback, Int count)`
- **Function**: `callback_name(T callback) -> StringLiteral`

## Trait UIExpression

- **Function**: `append_term(UIScope<G> scope, StringLiteral action, T term, BindingExpression expr)`

## Trait PathPosition

```text
 the position of a PathIndex a simulation_events rule captured
```

- **Function**: `path_position(T index) -> Int`

## Trait UISelect

- **Function**: `selection_name(T select) -> StringLiteral`

## Trait UIEvent

- **Function**: `resolve_event(UIScope<G> scope, E handler, Vector<ResolvedClick> out)`

## Trait InlineEvents

- **Function**: `append_inline(UIScope<G> scope, K kind, Vector<ResolvedClick> clicks)`
