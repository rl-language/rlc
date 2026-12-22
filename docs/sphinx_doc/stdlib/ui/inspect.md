# inspect.rl

## Class SceneTarget

### Fields
- `StringLiteral widget`
- `Vector<String> indices`
- `Vector<ResolvedClick> clicks`

## Class SceneInspector

### Fields
- `UIScope<G> scope`
- `Vector<SceneTarget> targets`

## Free Functions

- **Function**: `record_target<G, K>(SceneInspector<G> inspector, K kind, Vector<ResolvedClick> clicks)`
- **Function**: `inspect_kind<G, K, V>(SceneInspector<G> inspector, K kind, V value)`
- **Function**: `inspect_kind<G, K, V, C, P>(SceneInspector<G> inspector, K kind, V value, Cursor<C, P> pending)`
- **Function**: `inspect_branch<Ctx, G, K, V, P>(SceneInspector<G> inspector, K kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_simulation<G, K, V, C, P>(SceneInspector<G> inspector, K kind, V value, Cursor<C, P> pending)`
- **Function**: `inspect_value<G, V>(SceneInspector<G> inspector, V value)`
- **Function**: `inspect_value<G, V, C, P>(SceneInspector<G> inspector, V value, Cursor<C, P> pending)`
- **Function**: `inspect_element<Ctx, G, P, K, V>(SceneInspector<G> inspector, K kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_collection<Ctx, G, P, K, V>(SceneInspector<G> inspector, K kind, V value, Int limit, Cursor<Ctx, P> pending)`
- **Function**: `inspect_children<Ctx, G, P, V, C : Int, Kinds>(SceneInspector<G> inspector, Grid<C, Kinds...> kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_children<Ctx, G, P, V, Kinds>(SceneInspector<G> inspector, List<Kinds...> kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_children<Ctx, G, P, V, X : StringLiteral, Y : StringLiteral, Kinds>(SceneInspector<G> inspector, Scatter<X, Y, Kinds...> kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_children<Ctx, G, P, V, Kinds>(SceneInspector<G> inspector, Fields<Kinds...> kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_children<Ctx, G, P, V, Count : Int, Names>(SceneInspector<G> inspector, NamedFields<Count, Names> kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_children<Ctx, G, P, V, Actions>(SceneInspector<G> inspector, ActionButtons<Actions...> kind, V value, Cursor<Ctx, P> pending)`

```text
 a target for each button
```

- **Function**: `inspect_children<Ctx, G, P, V, Actions>(SceneInspector<G> inspector, LegalButtons<Actions...> kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_children<Ctx, G, P, V, A, X : Function, Y : Function, K>(SceneInspector<G> inspector, ActionSpots<A, X, Y, K> kind, V value, Cursor<Ctx, P> pending)`

```text
 one target for all the values
```

- **Function**: `inspect_children<Ctx, G, P, V, F : Function, K, Otherwise>(SceneInspector<G> inspector, When<F, K, Otherwise...> kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_children<Ctx, G, P, V, K, Otherwise>(SceneInspector<G> inspector, OwnerOnly<K, Otherwise...> kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_children<Ctx, G, P, V, F : Function, K>(SceneInspector<G> inspector, Computed<F, K> kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_children<Ctx, G, P, V, X : Function, Y : Function, Kinds>(SceneInspector<G> inspector, Placed<X, Y, Kinds...> kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_children<Ctx, G, P, V, Name : StringLiteral, Kinds>(SceneInspector<G> inspector, Field<Name, Kinds...> kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_children<Ctx, G, P, V, Kinds>(SceneInspector<G> inspector, Column<Kinds...> kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_children<Ctx, G, P, V, Kinds>(SceneInspector<G> inspector, Row<Kinds...> kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_children<Ctx, G, P, V, Kinds>(SceneInspector<G> inspector, Layers<Kinds...> kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_children<Ctx, G, P, V, S : Sizes, K>(SceneInspector<G> inspector, Style<S, K> kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_children<Ctx, G, P, V, Title : StringLiteral, K>(SceneInspector<G> inspector, Titled<Title, K> kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `inspect_children<Ctx, G, P, V, K, Handlers>(SceneInspector<G> inspector, WithEvents<K, Handlers...> kind, V value, Cursor<Ctx, P> pending)`
- **Function**: `resolve_scene<G>(G game) -> Vector<SceneTarget>`
- **Function**: `inspect_children<Ctx, G, P, T, Columns : Int, Rows : Int>(SceneInspector<G> inspector, Grid2D kind, T[Columns][Rows] value, Cursor<Ctx, P> pending)`

## Traits

## Trait SceneContainer

- **Function**: `inspect_children(SceneInspector<G> inspector, K kind, V value)`

## Trait TraversalContainer

- **Function**: `inspect_children(SceneInspector<G> inspector, K kind, V value, P pending)`
