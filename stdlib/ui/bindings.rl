# Resolve a scene branch to checked, backend-independent click descriptions.
import ui.scene
import ui.values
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
#
# A term that is not an index has a negative position: -1 for a constant, -2
# for a selection, -3 for the value a button of ActionButtons stands for,
# -4 for a call, and -5 for the value a target of ActionSpots stands for,
# whose number among them is constant. The terms of the arguments of a call
# follow it, with their number for each argument in argument_sizes.
cls BindingTerm:
    Bool path_index
    Int position
    Int constant
    StringLiteral field
    # the name of the selection that Selected<Name> reads, with position -2
    StringLiteral selection
    # the function a call calls, with position -4
    StringLiteral function
    Vector<Int> argument_sizes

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

# the number of Int arguments F takes after the game, or -1 when it takes
# something else
fun arity_after_game(type F, type G) -> Int:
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

fun callback_arity(type F, type G) -> Int:
    if !(function_result(F) is Void):
        return -1
    return arity_after_game(F, G)

fun call_arity(type F, type G) -> Int:
    if !(function_result(F) is Int):
        return -1
    return arity_after_game(F, G)

fun returns_bool(type F) -> Bool:
    return function_result(F) is Bool

# whether F takes a V, and maybe the viewer after it
fun asks_about(type F, type V) -> Bool:
    let count = 0
    for A in function_inputs(F):
        if count == 0:
            if !(A is V):
                return false
        else:
            if !(A is Int):
                return false
        count = count + 1
    return count == 1 or count == 2

# whether a function that asks_about something also takes the viewer
fun asks_viewer(type F) -> Bool:
    let count = 0
    for A in function_inputs(F):
        count = count + 1
    return count == 2

fun<G> signature_error(UIScope<G> scope, StringLiteral function, StringLiteral result, Int count):
    let message = s(function) + " must return "s + s(result) + " and take "s + s(type_name(G))
    let i = 0
    while i < count:
        message.append(", Int")
        i = i + 1
    error_at(scope.event_location, message)

fun<G, Function F> check_callback(UIScope<G> scope, Callback<F> callback, Int count):
    if callback_arity(F, G) != count:
        signature_error(scope, function_name(F), "Void", count)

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
        error_at(scope.event_location, "expected Index, Constant, Add, Get, Selected or Call in UI event")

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

fun<G, Function F, Args...> append_term(UIScope<G> scope, StringLiteral action, Call<F, Args...> arg, BindingExpression expr):
    let term : BindingTerm
    term.position = -4
    term.function = function_name(F)
    let nested : BindingExpression
    for name, argument of arg:
        let before = nested.terms.size()
        resolve_argument(scope, action, argument, nested)
        term.argument_sizes.append(nested.terms.size() - before)
    if call_arity(F, G) != term.argument_sizes.size():
        signature_error(scope, function_name(F), "Int", term.argument_sizes.size())
    expr.terms.append(term)
    let i = 0
    while i < nested.terms.size():
        expr.terms.append(nested.terms.get(i))
        i = i + 1

# The value a button stands for, which action_buttons fills in.
fun append_choice(BindingExpression expr):
    let term : BindingTerm
    term.position = -3
    expr.terms.append(term)

fun<G> append_term(UIScope<G> scope, StringLiteral action, Values arg, BindingExpression expr):
    append_choice(expr)

fun<G, Int Count, StringLiteral[Count] Names> append_term(UIScope<G> scope, StringLiteral action, Choice<Count, Names> arg, BindingExpression expr):
    append_choice(expr)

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

# the values of an enum argument, which is given by its index
fun<T> enum_bounds(T value) -> ArgumentBounds:
    let bounds : ArgumentBounds
    bounds.bounded = true
    bounds.high = enum_names(value).size()
    return bounds

fun<G, A, E> resolve_click(UIScope<G> scope, A action, E event, Int button) -> ResolvedClick:
    scope.interactive = true
    let click : ResolvedClick
    click.location = scope.event_location
    click.button = button
    click.name = type_name(A)
    for field, arg of event:
        let expr : BindingExpression
        resolve_argument(scope, click.name, arg, expr)
        click.arguments.append(expr)
    let count = click.arguments.size()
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
                        if argument is EnumMembers:
                            click.bounds.append(enum_bounds(argument))
                        else:
                            error_at(scope.event_location, "UI index requires an Int, BInt, Bool or enum action argument")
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

# an argument that is the constant value
fun constant_argument(Int value) -> BindingExpression:
    let term : BindingTerm
    term.position = -1
    term.constant = value
    let expr : BindingExpression
    expr.terms.append(term)
    return expr

# ---- buttons made from actions

# a button of ActionButtons
cls ActionButton:
    String title
    ResolvedClick click
    # the number of the argument that has a button for each value, or -1
    Int chosen

# "Begin move" for GameBeginMove, an action of Game
fun action_title(StringLiteral action, StringLiteral game) -> String:
    let text = s(action)
    let title = ""s
    let i = s(game).size()
    while i < text.size():
        let c = text.get(i)
        if title.size() != 0 and c >= 'A' and c <= 'Z':
            title.append(' ')
            title.append(c + byte(32))
        else:
            title.append(c)
        i = i + 1
    return title

# the names of the values of an argument, from the smallest, or none when
# its type has no list of values
fun<T> value_names(T argument) -> Vector<String>:
    let names : Vector<String>
    if argument is Bool:
        names.append("no"s)
        names.append("yes"s)
    else:
        if argument is UIBounded:
            let bounds = ui_bounds(argument)
            let value = bounds.low
            while value < bounds.high:
                names.append(to_string(value))
                value = value + 1
        else:
            if argument is EnumMembers:
                names = enum_names(argument)
    return names

# A choice between the values of an argument. The names of the choice
# replace those of the values.
trait<T> UIChoice:
    fun choose_names(T choice, Vector<String> names)

fun choose_names(Values choice, Vector<String> names):
    return

fun<Int Count, StringLiteral[Count] Names> choose_names(Choice<Count, Names> choice, Vector<String> names):
    names.clear()
    let i = 0
    while i < Count:
        names.append(s(Names[i]))
        i = i + 1

# The buttons of action: one, or one for each value of the argument that
# the input rules make a choice.
fun<G, A> action_buttons(UIScope<G> scope, A action) -> Vector<ActionButton>:
    let event : action_click(A)
    let click = resolve_click(scope, action, event, 1)
    let title = action_title(type_name(A), type_name(G))
    let chosen = -1
    let names : Vector<String>
    let position = 0
    for name, source, argument of event, action:
        if source is UIChoice:
            let which = click.fields.get(position) + " of "s + s(type_name(A))
            if chosen != -1:
                error_at(scope.event_location, "ActionButtons can choose the value of one argument only, say with an input rule where "s + which + " comes from"s)
            chosen = position
            names = value_names(argument)
            let count = names.size()
            if count == 0:
                error_at(scope.event_location, "say with an input rule where "s + which + " comes from, since its type has no list of values"s)
            choose_names(source, names)
            if names.size() != count:
                error_at(scope.event_location, which + " has "s + to_string(count) + " values, but its Choice has "s + to_string(names.size()) + " names"s)
        position = position + 1
    let buttons : Vector<ActionButton>
    if chosen == -1:
        let button : ActionButton
        button.title = title
        button.click = click
        button.chosen = -1
        buttons.append(button)
        return buttons
    let i = 0
    while i < names.size():
        let button : ActionButton
        button.title = title + " "s + names.get(i)
        button.click = click
        button.chosen = chosen
        button.click.arguments.get(chosen) = constant_argument(click.bounds.get(chosen).low + i)
        buttons.append(button)
        i = i + 1
    return buttons

# ---- targets for the values of an action

# The click of an action whose free arguments are terms with position -5,
# and the values of each: from low, to high excluded.
cls ActionValues:
    ResolvedClick click
    Vector<Int> lows
    Vector<Int> highs

fun<G, A> action_values(UIScope<G> scope, A action) -> ActionValues:
    let event : action_click(A)
    let values : ActionValues
    values.click = resolve_click(scope, action, event, 1)
    let position = 0
    for name, source, argument of event, action:
        if source is UIChoice:
            let bounds = values.click.bounds.get(position)
            if bounds.boolean:
                bounds.high = 2
            else if !bounds.bounded:
                error_at(scope.event_location, "say with an input rule where "s + values.click.fields.get(position) + " of "s + s(type_name(A)) + " comes from, since its type has no list of values"s)
            let term : BindingTerm
            term.position = -5
            term.constant = values.lows.size()
            let expr : BindingExpression
            expr.terms.append(term)
            values.click.arguments.get(position) = expr
            values.lows.append(bounds.low)
            values.highs.append(bounds.high)
        position = position + 1
    return values

# Checks that F gives a coordinate from the game and count Ints. Returns
# whether it takes the viewer after them.
fun<G, Function F> check_position(UIScope<G> scope, Call<F> position, Int count) -> Bool:
    let arity = call_arity(F, G)
    if arity != count and arity != count + 1:
        scope.event_location = scope.scene_location
        signature_error(scope, function_name(F), "Int", count)
    return arity == count + 1

# The same for a function that gives both coordinates of a pixel.
fun<G, Function F> check_pixel(UIScope<G> scope, Call<F> position, Int count) -> Bool:
    let result : function_result(F)
    let coordinates = 0
    for field in number_fields(result):
        if field == "x"s or field == "y"s:
            coordinates = coordinates + 1
    let arity = arity_after_game(F, G)
    if coordinates != 2 or (arity != count and arity != count + 1):
        scope.event_location = scope.scene_location
        signature_error(scope, function_name(F), "a class with Int fields x and y", count)
    return arity == count + 1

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

# Computed values support field and index traversal but have no simulation path.
cls<T> ComputedRoot:
    T result

cls<T> RootTag:
    Bool unused

trait<T> DetachedRoot:
    fun computed_root(T root) -> Bool

fun<T> computed_root(RootTag<ComputedRoot<T>> root) -> Bool:
    return true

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
