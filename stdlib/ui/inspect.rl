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

fun<G, K, V> inspect_kind(SceneInspector<G> inspector, K kind, V value):
    record_target(inspector, kind, kind_events(inspector.scope, kind))
    if kind is SceneContainer<G, V>:
        inspect_children(inspector, kind, value)

fun<G, V> inspect_value(SceneInspector<G> inspector, V value):
    let previous = inspector.scope.scene_location
    inspector.scope.scene_location = source_location(to_scene(V))
    let kind : to_scene(V)
    inspect_kind(inspector, kind, value)
    inspector.scope.scene_location = previous
    inspector.scope.event_location = previous

fun<G, K, V> inspect_element(SceneInspector<G> inspector, K kind, V value):
    let given = false
    for name, child of kind:
        if !(child is UIIndex):
            if given:
                error_at(inspector.scope.scene_location, "only one element widget can be given")
            inspect_kind(inspector, child, value)
            given = true
    if !given:
        inspect_value(inspector, value)

map scene_element:
    for<T, Int N> T[N] -> T
    for<T, Int N> BoundedVector<T, N> -> T
    for<T> Vector<T> -> T

fun<G, K, V> inspect_collection(SceneInspector<G> inspector, K kind, V value, Int limit):
    let element : scene_element(V)
    let start = inspector.scope.names.size()
    bind_indices(kind, inspector.scope, limit, element)
    inspect_element(inspector, kind, element)
    unbind_indices(inspector.scope, start)

fun<G, V, Int C, Kinds...> inspect_children(SceneInspector<G> inspector, Grid<C, Kinds...> kind, V value):
    inspect_collection(inspector, kind, value, 2)

fun<G, V, Kinds...> inspect_children(SceneInspector<G> inspector, List<Kinds...> kind, V value):
    inspect_collection(inspector, kind, value, 1)

fun<G, V, StringLiteral X, StringLiteral Y, Kinds...> inspect_children(SceneInspector<G> inspector, Scatter<X, Y, Kinds...> kind, V value):
    inspect_collection(inspector, kind, value, 1)

fun<G, V, Kinds...> inspect_children(SceneInspector<G> inspector, Fields<Kinds...> kind, V value):
    for name, child of value:
        if !is_internal(name):
            inspect_value(inspector, child)

fun<G, V, StringLiteral Name, Kinds...> inspect_children(SceneInspector<G> inspector, Field<Name, Kinds...> kind, V value):
    for name, child of value:
        if s(name) == s(Name):
            inspect_element(inspector, kind, child)
            return
    error_at(inspector.scope.scene_location, "missing field "s + s(Name))

fun<G, V, Kinds...> inspect_children(SceneInspector<G> inspector, Column<Kinds...> kind, V value):
    for name, child of kind:
        inspect_kind(inspector, child, value)

fun<G, V, Kinds...> inspect_children(SceneInspector<G> inspector, Row<Kinds...> kind, V value):
    for name, child of kind:
        inspect_kind(inspector, child, value)

fun<G, V, Kinds...> inspect_children(SceneInspector<G> inspector, Layers<Kinds...> kind, V value):
    for name, child of kind:
        inspect_kind(inspector, child, value)

fun<G, V, Sizes S, K> inspect_children(SceneInspector<G> inspector, Style<S, K> kind, V value):
    inspect_kind(inspector, kind.child, value)

fun<G, V, StringLiteral Title, K> inspect_children(SceneInspector<G> inspector, Titled<Title, K> kind, V value):
    inspect_kind(inspector, kind.child, value)

fun<G, V, StringLiteral Title, Handlers...> inspect_children(SceneInspector<G> inspector, Button<Title, Handlers...> kind, V value):
    let handlers : Events<Handlers...>
    record_target(inspector, kind, resolve_events(inspector.scope, handlers))

fun<G, V, K, Handlers...> inspect_children(SceneInspector<G> inspector, WithEvents<K, Handlers...> kind, V value):
    let handlers : Events<Handlers...>
    record_target(inspector, kind, resolve_events(inspector.scope, handlers))
    inspect_kind(inspector, kind.child, value)

fun<G> resolve_scene(G game) -> Vector<SceneTarget>:
    let inspector : SceneInspector<G>
    inspect_value(inspector, game)
    return inspector.targets
