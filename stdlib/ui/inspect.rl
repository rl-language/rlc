# Enumerate a scene's interactive nodes in tree order, once per collection
# element type. This works even when the game starts with empty vectors.
import ui.bindings

cls SceneTarget:
    StringLiteral widget
    Vector<String> indices
    Vector<ResolvedClick> clicks

cls<G> SceneInspector:
    UIScope<G> scope
    Vector<SceneTarget> targets

trait<G, V, K> SceneContainer:
    fun inspect_children(SceneInspector<G> inspector, K kind, V value)

fun<G, K> record_target(SceneInspector<G> inspector, K kind, Vector<ResolvedClick> clicks):
    if clicks.size() == 0:
        return
    let target : SceneTarget
    target.widget = type_name(K)
    target.indices = inspector.scope.names
    target.clicks = clicks
    inspector.targets.append(target)

trait<G, V, P, K> TraversalContainer:
    fun inspect_children(SceneInspector<G> inspector, K kind, V value, P pending)

fun<G, K, V> inspect_kind(SceneInspector<G> inspector, K kind, V value):
    let empty : Cursor<Path<V>, Events<>>
    inspect_kind(inspector, kind, value, empty)

fun<G, K, V, C, P> inspect_kind(SceneInspector<G> inspector, K kind, V value, Cursor<C, P> pending):
    record_target(inspector, kind, kind_events(inspector.scope, kind, pending.handlers))
    let rest : Cursor<C, child_events(K, P)>
    inspect_branch(inspector, kind, value, rest)

fun<Ctx, G, K, V, P> inspect_branch(SceneInspector<G> inspector, K kind, V value, Cursor<Ctx, P> pending):
    if kind is TraversalContainer<G, V, Cursor<Ctx, P>>:
        inspect_children(inspector, kind, value, pending)
    else:
        if kind is SceneContainer<G, V>:
            inspect_children(inspector, kind, value)

fun<G, K, V, C, P> inspect_simulation(SceneInspector<G> inspector, K kind, V value, Cursor<C, P> pending):
    let origin : RootTag<path_root(C)>
    if origin is DetachedRoot:
        inspect_kind(inspector, kind, value, pending)
        return
    enter_simulation(inspector.scope, pending.path, value)
    let active : Cursor<C, pending_events(C, P)>
    inspect_kind(inspector, kind, value, active)
    leave_simulation(inspector.scope, pending.path)

fun<G, V> inspect_value(SceneInspector<G> inspector, V value):
    let empty : Cursor<Path<V>, Events<>>
    inspect_value(inspector, value, empty)

fun<G, V, C, P> inspect_value(SceneInspector<G> inspector, V value, Cursor<C, P> pending):
    let previous = inspector.scope.scene_location
    inspector.scope.scene_location = source_location(to_scene(C))
    let kind : to_scene(C)
    inspect_simulation(inspector, kind, value, pending)
    inspector.scope.scene_location = previous
    inspector.scope.event_location = previous

fun<Ctx, G, P, K, V> inspect_element(SceneInspector<G> inspector, K kind, V value, Cursor<Ctx, P> pending):
    let given = false
    for name, child of kind:
        if !(child is UIIndex) and !(child is StackAtPoint) and !(child is EveryIndex):
            if given:
                error_at(inspector.scope.scene_location, "only one element widget can be given")
            inspect_simulation(inspector, child, value, pending)
            given = true
    if !given:
        inspect_value(inspector, value, pending)

map scene_element:
    for<T, Int N> T[N] -> T
    for<T, Int N> BoundedVector<T, N> -> T
    for<T> Vector<T> -> T

fun<Ctx, G, P, K, V> inspect_collection(SceneInspector<G> inspector, K kind, V value, Int limit, Cursor<Ctx, P> pending):
    let element : scene_element(V)
    let start = inspector.scope.names.size()
    bind_indices(kind, inspector.scope, limit, element)
    let indexed : Cursor<indexed_path(Ctx), P>
    inspect_element(inspector, kind, element, indexed)
    unbind_indices(inspector.scope, start)

fun<Ctx, G, P, V, Int C, Kinds...> inspect_children(SceneInspector<G> inspector, Grid<C, Kinds...> kind, V value, Cursor<Ctx, P> pending):
    inspect_collection(inspector, kind, value, 2, pending)

fun<Ctx, G, P, V, Kinds...> inspect_children(SceneInspector<G> inspector, List<Kinds...> kind, V value, Cursor<Ctx, P> pending):
    inspect_collection(inspector, kind, value, 1, pending)

fun<Ctx, G, P, V, StringLiteral X, StringLiteral Y, Kinds...> inspect_children(SceneInspector<G> inspector, Scatter<X, Y, Kinds...> kind, V value, Cursor<Ctx, P> pending):
    inspect_collection(inspector, kind, value, 1, pending)

fun<Ctx, G, P, V, Kinds...> inspect_children(SceneInspector<G> inspector, Fields<Kinds...> kind, V value, Cursor<Ctx, P> pending):
    let paths : paths_type(Ctx)
    for name, child, path of value, paths:
        if !is_internal(name):
            inspect_value(inspector, child, at_field(pending, path))

fun<Ctx, G, P, V, Int Count, StringLiteral[Count] Names> inspect_children(SceneInspector<G> inspector, NamedFields<Count, Names> kind, V value, Cursor<Ctx, P> pending):
    let paths : paths_type(Ctx)
    let i = 0
    while i < Count:
        if !has_field(value, Names[i]):
            error_at(inspector.scope.scene_location, "missing field "s + s(Names[i]))
        for name, child, path of value, paths:
            if s(name) == s(Names[i]):
                inspect_value(inspector, child, at_field(pending, path))
        i = i + 1

# a target for each button
fun<Ctx, G, P, V, Actions...> inspect_children(SceneInspector<G> inspector, ActionButtons<Actions...> kind, V value, Cursor<Ctx, P> pending):
    for name, action of kind:
        for button in action_buttons(inspector.scope, action):
            let clicks : Vector<ResolvedClick>
            clicks.append(button.click)
            record_target(inspector, kind, clicks)

fun<Ctx, G, P, V, Actions...> inspect_children(SceneInspector<G> inspector, LegalButtons<Actions...> kind, V value, Cursor<Ctx, P> pending):
    for name, action of kind:
        for button in action_buttons(inspector.scope, action):
            let clicks : Vector<ResolvedClick>
            clicks.append(button.click)
            record_target(inspector, kind, clicks)

# one target for all the values
fun<Ctx, G, P, V, A, Function X, Function Y, K> inspect_children(SceneInspector<G> inspector, ActionSpots<A, X, Y, K> kind, V value, Cursor<Ctx, P> pending):
    let clicks : Vector<ResolvedClick>
    clicks.append(action_values(inspector.scope, kind.action).click)
    record_target(inspector, kind, clicks)

fun<Ctx, G, P, V, A, Function F, K> inspect_children(SceneInspector<G> inspector, ActionSpotsAt<A, F, K> kind, V value, Cursor<Ctx, P> pending):
    let clicks : Vector<ResolvedClick>
    clicks.append(action_values(inspector.scope, kind.action).click)
    record_target(inspector, kind, clicks)

fun<Ctx, G, P, V, Function F, K, Otherwise...> inspect_children(SceneInspector<G> inspector, When<F, K, Otherwise...> kind, V value, Cursor<Ctx, P> pending):
    for name, child of kind:
        inspect_kind(inspector, child, value, pending)

fun<Ctx, G, P, V, K, Otherwise...> inspect_children(SceneInspector<G> inspector, OwnerOnly<K, Otherwise...> kind, V value, Cursor<Ctx, P> pending):
    for name, child of kind:
        inspect_kind(inspector, child, value, pending)

fun<Ctx, G, P, V, Function F, K> inspect_children(SceneInspector<G> inspector, Computed<F, K> kind, V value, Cursor<Ctx, P> pending):
    let result : function_result(F)
    let detached : Cursor<Path<ComputedRoot<function_result(F)>, "result">, P>
    inspect_kind(inspector, kind.child, result, detached)

fun<Ctx, G, P, V, Function X, Function Y, Kinds...> inspect_children(SceneInspector<G> inspector, Placed<X, Y, Kinds...> kind, V value, Cursor<Ctx, P> pending):
    inspect_collection(inspector, kind, value, 1, pending)

fun<Ctx, G, P, V, Function F, Kinds...> inspect_children(SceneInspector<G> inspector, PlacedAt<F, Kinds...> kind, V value, Cursor<Ctx, P> pending):
    inspect_collection(inspector, kind, value, 1, pending)

fun<Ctx, G, P, V, StringLiteral Name, Kinds...> inspect_children(SceneInspector<G> inspector, Field<Name, Kinds...> kind, V value, Cursor<Ctx, P> pending):
    let paths : paths_type(Ctx)
    for name, child, path of value, paths:
        if s(name) == s(Name):
            inspect_element(inspector, kind, child, at_field(pending, path))
            return
    error_at(inspector.scope.scene_location, "missing field "s + s(Name))

fun<Ctx, G, P, V, Kinds...> inspect_children(SceneInspector<G> inspector, Column<Kinds...> kind, V value, Cursor<Ctx, P> pending):
    for name, child of kind:
        inspect_kind(inspector, child, value, pending)

fun<Ctx, G, P, V, Kinds...> inspect_children(SceneInspector<G> inspector, Row<Kinds...> kind, V value, Cursor<Ctx, P> pending):
    for name, child of kind:
        inspect_kind(inspector, child, value, pending)

fun<Ctx, G, P, V, Int Width, Kinds...> inspect_children(SceneInspector<G> inspector, Wrap<Width, Kinds...> kind, V value, Cursor<Ctx, P> pending):
    for name, child of kind:
        inspect_kind(inspector, child, value, pending)

fun<Ctx, G, P, V, Kinds...> inspect_children(SceneInspector<G> inspector, Layers<Kinds...> kind, V value, Cursor<Ctx, P> pending):
    for name, child of kind:
        inspect_kind(inspector, child, value, pending)

fun<Ctx, G, P, V, Sizes S, K> inspect_children(SceneInspector<G> inspector, Style<S, K> kind, V value, Cursor<Ctx, P> pending):
    inspect_kind(inspector, kind.child, value, pending)

fun<Ctx, G, P, V, Function F, Circle C, K> inspect_children(SceneInspector<G> inspector, Disc<F, C, K> kind, V value, Cursor<Ctx, P> pending):
    inspect_kind(inspector, kind.child, value, pending)

fun<Ctx, G, P, V, K> inspect_children(SceneInspector<G> inspector, Framed<K> kind, V value, Cursor<Ctx, P> pending):
    inspect_kind(inspector, kind.child, value, pending)

fun<Ctx, G, P, V, K> inspect_children(SceneInspector<G> inspector, Unmarked<K> kind, V value, Cursor<Ctx, P> pending):
    inspect_kind(inspector, kind.child, value, pending)

fun<Ctx, G, P, V, Area A, K> inspect_children(SceneInspector<G> inspector, Boxed<A, K> kind, V value, Cursor<Ctx, P> pending):
    inspect_kind(inspector, kind.child, value, pending)

fun<Ctx, G, P, V, Function F, K, Args...> inspect_children(SceneInspector<G> inspector, ComputedFor<F, K, Args...> kind, V value, Cursor<Ctx, P> pending):
    let result : function_result(F)
    let detached : Cursor<Path<ComputedRoot<function_result(F)>, "result">, P>
    inspect_kind(inspector, kind.child, result, detached)

fun<Ctx, G, P, V, StringLiteral Title, K> inspect_children(SceneInspector<G> inspector, Titled<Title, K> kind, V value, Cursor<Ctx, P> pending):
    inspect_kind(inspector, kind.child, value, pending)

fun<Ctx, G, P, V, K, Handlers...> inspect_children(SceneInspector<G> inspector, WithEvents<K, Handlers...> kind, V value, Cursor<Ctx, P> pending):
    inspect_kind(inspector, kind.child, value, pending)

fun<G> resolve_scene(G game) -> Vector<SceneTarget>:
    let inspector : SceneInspector<G>
    inspect_value(inspector, game)
    return inspector.targets

fun<Ctx, G, P, T, Int Columns, Int Rows> inspect_children(SceneInspector<G> inspector, Grid2D kind, T[Columns][Rows] value, Cursor<Ctx, P> pending):
    inspect_children(inspector, matrix_layout(value), value, pending)
