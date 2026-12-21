# Resolve a scene branch to checked, backend-independent click descriptions.
import ui.scene
import action
import diagnostics
import collections.vector
import bounded_arg
import string

cls ArgumentBounds:
    Bool bounded
    Int low
    Int high
    # a Bool field, which receives whether the argument is not 0
    Bool boolean

# Addition is flattened to a sum of constants, indices and field reads.
cls BindingTerm:
    Bool path_index
    Int position
    Int constant
    StringLiteral field
    # the name of the selection that Selected<Name> reads, with position -2
    StringLiteral selection

cls BindingExpression:
    Vector<BindingTerm> terms

cls ResolvedClick:
    Int button
    StringLiteral name
    Bool callback
    # a Select click, which stores its argument under name
    Bool select
    Vector<BindingExpression> arguments
    Vector<ArgumentBounds> bounds
    # the names of the fields of the action, in order
    Vector<String> fields
    # the event, where errors about the click point
    StringLiteral location

cls UIScopeCallback:
    StringLiteral name
    Int arity

cls EventMatch:
    StringLiteral location
    StringLiteral simulation
    Bool found
    StringLiteral first

cls<G> UIScope:
    Vector<EventMatch> matches
    Vector<String> names
    Vector<Vector<String>> fields
    Bool interactive
    Vector<UIScopeCallback> callbacks
    StringLiteral scene_location
    StringLiteral event_location

trait<T> UIIndex:
    fun index_name(T index) -> StringLiteral

fun<StringLiteral Name> index_name(Index<Name> index) -> StringLiteral:
    return Name

fun<G> lookup_index(UIScope<G> scope, StringLiteral name) -> Int:
    let i = 0
    while i < scope.names.size():
        if scope.names.get(i) == s(name):
            return i
        i = i + 1
    return -1

# The Int and BInt fields of element, which Get can read.
fun<T> number_fields(T element) -> Vector<String>:
    let fields : Vector<String>
    if is_class(T):
        for key, member of element:
            if member is Int:
                fields.append(s(key))
            else:
                if member is UIBounded:
                    fields.append(s(key))
    return fields

fun<K, G, T> bind_indices(K kind, UIScope<G> scope, Int limit, T element):
    let start = scope.names.size()
    for field, child of kind:
        if child is UIIndex:
            let name = index_name(child)
            if lookup_index(scope, name) >= 0:
                error_at(scope.scene_location, "duplicate UI index binding "s + "\""s + s(name) + "\""s)
            if scope.names.size() - start >= limit:
                error_at(scope.scene_location, "too many index bindings for collection")
            scope.names.append(s(name))
            scope.fields.append(number_fields(element))

fun<G> unbind_indices(UIScope<G> scope, Int start):
    scope.names.resize(start)
    scope.fields.resize(start)

trait<T> UIBounded:
    fun ui_bounds(T value) -> ArgumentBounds

fun<Int Lo, Int Hi> ui_bounds(BInt<Lo, Hi> value) -> ArgumentBounds:
    let bounds : ArgumentBounds
    bounds.bounded = true
    bounds.low = Lo
    bounds.high = Hi
    return bounds

trait<G, T> UICallback:
    fun check_callback(UIScope<G> scope, T callback, Int count)
    fun callback_name(T callback) -> StringLiteral

fun<Function F> callback_name(Callback<F> callback) -> StringLiteral:
    return function_name(F)

fun callback_arity(type F, type G) -> Int:
    if !(function_result(F) is Void):
        return -1
    let count = -1
    for A in function_inputs(F):
        if count == -1:
            if !(A is G):
                return -1
        else:
            if !(A is Int):
                return -1
        count = count + 1
    return count

fun<G, Function F> check_callback(UIScope<G> scope, Callback<F> callback, Int count):
    if callback_arity(F, G) != count:
        let message = s(function_name(F)) + " must return Void and take "s + s(type_name(G))
        let i = 0
        while i < count:
            message.append(", Int")
            i = i + 1
        error_at(scope.event_location, message)

fun<G> require_index(UIScope<G> scope, StringLiteral name, StringLiteral action) -> Int:
    let position = lookup_index(scope, name)
    if position < 0:
        let message = "unbound UI index "s + "\""s + s(name) + "\""s + " in "s + s(action)
        message.append(". Available indices: ")
        if scope.names.size() == 0:
            message.append("none")
        let i = 0
        while i < scope.names.size():
            if i != 0:
                message.append(", ")
            message.append(scope.names.get(i))
            i = i + 1
        error_at(scope.event_location, message)
    return position

trait<G, T> UIExpression:
    fun append_term(UIScope<G> scope, StringLiteral action, T term, BindingExpression expr)

fun<G, T> resolve_argument(UIScope<G> scope, StringLiteral action, T arg, BindingExpression expr):
    if arg is UIExpression<G>:
        append_term(scope, action, arg, expr)
    else:
        error_at(scope.event_location, "expected Index, Constant, Add, Get or Selected in UI event")

fun<G, StringLiteral Name> append_term(UIScope<G> scope, StringLiteral action, Index<Name> arg, BindingExpression expr):
    let term : BindingTerm
    term.position = require_index(scope, Name, action)
    expr.terms.append(term)

fun<G, Int N> append_term(UIScope<G> scope, StringLiteral action, PathIndex<Int, N> arg, BindingExpression expr):
    let term : BindingTerm
    term.path_index = true
    term.position = N
    expr.terms.append(term)

fun<G, Int N> append_term(UIScope<G> scope, StringLiteral action, Constant<N> arg, BindingExpression expr):
    let term : BindingTerm
    term.position = -1
    term.constant = N
    expr.terms.append(term)

fun<G, L, R> append_term(UIScope<G> scope, StringLiteral action, Add<L, R> arg, BindingExpression expr):
    resolve_argument(scope, action, arg.left, expr)
    resolve_argument(scope, action, arg.right, expr)

fun<G, StringLiteral Name> append_term(UIScope<G> scope, StringLiteral action, Selected<Name> arg, BindingExpression expr):
    let term : BindingTerm
    term.position = -2
    term.selection = Name
    expr.terms.append(term)

# the position of a PathIndex a simulation_events rule captured
trait<T> PathPosition:
    fun path_position(T index) -> Int

fun<Int N> path_position(PathIndex<Int, N> index) -> Int:
    return N

fun<G, I, StringLiteral Name> append_term(UIScope<G> scope, StringLiteral action, Get<I, Name> arg, BindingExpression expr):
    # A field of the element a path captured. The element is known from
    # the path, so checking the field is left to the backend.
    if arg.index is PathPosition:
        let term : BindingTerm
        term.path_index = true
        term.position = path_position(arg.index)
        term.field = Name
        expr.terms.append(term)
        return
    if arg.index is UIIndex:
        let term : BindingTerm
        term.position = require_index(scope, index_name(arg.index), action)
        let i = 0
        while i < scope.fields.get(term.position).size():
            if scope.fields.get(term.position).get(i) == s(Name):
                term.field = Name
                expr.terms.append(term)
                return
            i = i + 1
        error_at(scope.event_location, "expected an Int or BInt field named "s + s(Name) + " on "s + s(index_name(arg.index)))
    else:
        error_at(scope.event_location, "Get requires an Index binding or a path capture")

trait<T> UISelect:
    fun selection_name(T select) -> StringLiteral

fun<StringLiteral Name> selection_name(Select<Name> select) -> StringLiteral:
    return Name

fun<G, A, E> resolve_click(UIScope<G> scope, A action, E event, Int button) -> ResolvedClick:
    return resolve_click(scope, action, event, button, 0)

# The click of event, whose last missing arguments the caller appends to
# the arguments of the result, as a generator that makes one widget for
# each value of an argument does.
fun<G, A, E> resolve_click(UIScope<G> scope, A action, E event, Int button, Int missing) -> ResolvedClick:
    scope.interactive = true
    let click : ResolvedClick
    click.location = scope.event_location
    click.button = button
    click.name = type_name(A)
    for field, arg of event:
        let expr : BindingExpression
        resolve_argument(scope, click.name, arg, expr)
        click.arguments.append(expr)
    let count = click.arguments.size() + missing
    if action is UISelect:
        if count != 1:
            error_at(scope.event_location, "Select expects one argument, the value to select")
        click.select = true
        click.name = selection_name(action)
    else if action is UICallback<G>:
        check_callback(scope, action, count)
        click.callback = true
        click.name = callback_name(action)
        let callback : UIScopeCallback
        callback.name = click.name
        callback.arity = count
        scope.callbacks.append(callback)
    else:
        if action is ApplicableTo<G>:
            for name, argument of action:
                click.fields.append(s(name))
                if argument is Int:
                    let empty : ArgumentBounds
                    click.bounds.append(empty)
                else if argument is Bool:
                    let boolean : ArgumentBounds
                    boolean.boolean = true
                    click.bounds.append(boolean)
                else:
                    if argument is UIBounded:
                        click.bounds.append(ui_bounds(argument))
                    else:
                        error_at(scope.event_location, "UI index requires an Int, BInt or Bool action argument")
            let expected = click.bounds.size()
            if count != expected:
                let message = s(type_name(A)) + " expects "s + to_string(expected)
                message.append(" UI binding")
                if expected != 1:
                    message.append("s")
                message.append(", received ")
                message.append(to_string(count))
                error_at(scope.event_location, message)
        else:
            error_at(scope.event_location, "UI action cannot be applied to this game")
    return click

# an argument that is the constant value, for resolve_click with missing
# arguments
fun constant_argument(Int value) -> BindingExpression:
    let term : BindingTerm
    term.position = -1
    term.constant = value
    let expr : BindingExpression
    expr.terms.append(term)
    return expr

trait<G, E> UIEvent:
    fun resolve_event(UIScope<G> scope, E handler, Vector<ResolvedClick> out)

fun<G, E> collect_events(UIScope<G> scope, E handler, Vector<ResolvedClick> out):
    if handler is UIEvent<G>:
        resolve_event(scope, handler, out)
    else:
        error_at(scope.event_location, "unknown UI event")

fun<G, A, Args...> resolve_event(UIScope<G> scope, OnClick<A, Args...> handler, Vector<ResolvedClick> out):
    let action : A
    out.append(resolve_click(scope, action, handler, 1))

fun<G, A, Args...> resolve_event(UIScope<G> scope, OnRightClick<A, Args...> handler, Vector<ResolvedClick> out):
    let action : A
    out.append(resolve_click(scope, action, handler, 3))

fun<G, Handlers...> resolve_event(UIScope<G> scope, Events<Handlers...> group, Vector<ResolvedClick> out):
    for name, handler of group:
        collect_events(scope, handler, out)

# Layout nodes forward the cursor unchanged. Simulation fields and
# collection elements advance the path independently of pending handlers.
cls<C, P> Cursor:
    C path
    P handlers

cls<Paths...> FieldPaths:
    Paths paths...

fun paths_type(type C) -> type:
    return FieldPaths<field_paths(C)...>

fun<C, P, F> at_field(Cursor<C, P> cursor, F path) -> Cursor<F, P>:
    let child : Cursor<F, P>
    return child

# The first field is the newest simulation rule. Older rules follow it in
# reverse stack order. Only the matching metadata needs runtime storage.
cls<E, Older...> PendingEvents:
    E newest
    Older previous...

fun pending_events(type V, type P) -> type:
    if simulation_events(V) is Events<>:
        return P
    return PendingEvents<simulation_events(V), field_types(P)...>

fun child_events(type K, type P) -> type:
    if behaviours(K) is ClickTarget:
        return Events<>
    return P

fun<G, V, T> enter_simulation(UIScope<G> scope, V path, T value):
    let handlers : simulation_events(V)
    if !(handlers is Events<>):
        let match : EventMatch
        match.location = source_location(simulation_events(V))
        match.simulation = type_name(T)
        scope.matches.append(match)

fun<G, V> leave_simulation(UIScope<G> scope, V value):
    let handlers : simulation_events(V)
    if !(handlers is Events<>):
        let match = scope.matches.back()
        if !match.found:
            error_at(match.location, "no clickable target for simulation events on "s + s(match.simulation))
        scope.matches.drop_back(1)

fun<G, E> append_events(UIScope<G> scope, E handlers, Vector<ResolvedClick> clicks):
    let start = clicks.size()
    collect_events(scope, handlers, clicks)
    let i = start
    while i < clicks.size():
        let j = 0
        while j < i:
            if clicks.get(j).button == clicks.get(i).button:
                error_at(scope.event_location, "duplicate event for the same mouse button")
            j = j + 1
        i = i + 1

fun<G, E> resolve_events(UIScope<G> scope, E handlers) -> Vector<ResolvedClick>:
    let clicks : Vector<ResolvedClick>
    append_events(scope, handlers, clicks)
    return clicks

trait<G, K> InlineEvents:
    fun append_inline(UIScope<G> scope, K kind, Vector<ResolvedClick> clicks)

fun<G, StringLiteral Title, H...> append_inline(UIScope<G> scope, Button<Title, H...> kind, Vector<ResolvedClick> clicks):
    let handlers : Events<H...>
    append_events(scope, handlers, clicks)

fun<G, K, H...> append_inline(UIScope<G> scope, WithEvents<K, H...> kind, Vector<ResolvedClick> clicks):
    let handlers : Events<H...>
    append_events(scope, handlers, clicks)

fun<G, K, P> kind_events(UIScope<G> scope, K kind, P pending) -> Vector<ResolvedClick>:
    let handlers : events(K)
    scope.event_location = source_location(events(K))
    let clicks = resolve_events(scope, handlers)
    scope.event_location = scope.scene_location
    if kind is InlineEvents<G>:
        append_inline(scope, kind, clicks)
    let behaviour : behaviours(K)
    if behaviour is ClickTarget:
        let i = scope.matches.size()
        for field, event of pending:
            i = i - 1
            scope.event_location = scope.matches.get(i).location
            if scope.matches.get(i).found:
                let message = "ambiguous clickable target for simulation events on "s + s(scope.matches.get(i).simulation)
                message.append(": "s + s(scope.matches.get(i).first) + " and "s + s(type_name(K)))
                error_at(scope.event_location, message)
            scope.matches.get(i).found = true
            scope.matches.get(i).first = type_name(K)
            append_events(scope, event, clicks)
        scope.event_location = scope.scene_location
    return clicks

fun<G, K> kind_events(UIScope<G> scope, K kind) -> Vector<ResolvedClick>:
    let empty : Events<>
    return kind_events(scope, kind, empty)
