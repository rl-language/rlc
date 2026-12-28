# Interaction state for interpreted scenes. IDs belong to one traversal.
import ui.signatures
import ui.scene
import ui.svg_layout

cls TextSelection:
    String name
    Int index

cls TextView:
    SvgLayout layout
    Int seat
    Bool describe
    Vector<TextSelection> selections
    Vector<Int> indices
    Int count
    Int target
    Bool handled

    fun init():
        self.layout.init()
        self.seat = -1
        self.indices.init()
        self.selections.init()
        self.count = 0
        self.target = -1
        self.handled = false
        self.describe = false

    fun selected(StringLiteral name) -> Int:
        for item in self.selections:
            if item.name == name:
                return item.index
        return -1

    fun choose(StringLiteral name, Int index):
        for item in self.selections:
            if item.name == name:
                item.index = index
                return
        let item : TextSelection
        item.name = s(name)
        item.index = index
        self.selections.append(item)

    fun offer(Bool secondary, String description):
        let id = self.count
        self.count = self.count + 1
        self.handled = self.target == id
        if self.layout.active and self.layout.last >= 0:
            ref node = self.layout.nodes.get(self.layout.last)
            if secondary:
                node.secondary = id
                node.secondary_label = description
            else:
                node.click = id
                node.click_label = description

trait<G, T> TextArgument:
    fun read_argument(G game, TextView view, T source, Int result) -> Bool

fun<G, Int N> read_argument(G game, TextView view, PathIndex<Int, N> source, Int result) -> Bool:
    if N >= view.indices.size():
        return false
    result = view.indices.get(N)
    return true

fun<G, Int N> read_argument(G game, TextView view, Constant<N> source, Int result) -> Bool:
    result = N
    return true

fun<G, StringLiteral Name> read_argument(G game, TextView view, Selected<Name> source, Int result) -> Bool:
    result = view.selected(Name)
    return result >= 0

fun<G, Function F, A, B> read_argument(G game, TextView view, Call<F, A, B> source, Int result) -> Bool:
    let args : Vector<Int>
    for arg of source:
        let n = 0
        if arg is TextArgument<G>:
            if !read_argument(game, view, arg, n):
                return false
            args.append(n)
    if args.size() == 2:
        if can F(game, args.get(0), args.get(1)):
            result = F(game, args.get(0), args.get(1))
            return true
    return false

fun<G, A> offer_move(G game, TextView view, A move, Bool secondary) -> Bool:
    if move is ApplicableTo<G>:
        if can apply(move, game):
            view.offer(secondary, s(type_name(A)) + " "s + to_string(move))
            if view.handled:
                apply(move, game)
            return true
    return false

trait<G, T> TextTarget:
    fun activate(G game, TextView view, T target, Vector<Int> args, Bool secondary) -> Bool

fun<G, StringLiteral Name> activate(G game, TextView view, Select<Name> target, Vector<Int> args, Bool secondary) -> Bool:
    if args.size() != 1:
        return false
    let index = args.get(0)
    view.offer(secondary, "select "s + s(Name) + " "s + to_string(index))
    if view.selected(Name) == index:
        if view.layout.active and view.layout.last >= 0:
            view.layout.nodes.get(view.layout.last).selected = true
    if view.handled:
        view.choose(Name, index)
    return true

fun<G, Function F> activate(G game, TextView view, ActionFrom<F> target, Vector<Int> args, Bool secondary) -> Bool:
    if args.size() == 1:
        if can F(game, args.get(0)):
            let move = F(game, args.get(0))
            return offer_move(game, view, move, secondary)
    return false

trait<T> TextNumber:
    fun fill_number(T value, Int n) -> Bool

fun<Int Low, Int High> fill_number(BInt<Low, High> value, Int n) -> Bool:
    if n < Low or n >= High:
        return false
    value.value = n
    return true

fun fill_number(Int value, Int n) -> Bool:
    value = n
    return true

fun<G, A, E> text_binding(G game, TextView view, A move, E event, Bool secondary) -> Bool:
    let args : Vector<Int>
    for source of event:
        let n = 0
        if source is TextArgument<G>:
            if !read_argument(game, view, source, n):
                return false
            args.append(n)
        else:
            return false
    if move is TextTarget<G>:
        return activate(game, view, move, args, secondary)
    else if move is ApplicableTo<G>:
        let i = 0
        for field of move:
            if i >= args.size():
                return false
            if field is TextNumber:
                if !fill_number(field, args.get(i)):
                    return false
            else:
                return false
            i = i + 1
        if i == args.size():
            return offer_move(game, view, move, secondary)
    return false

trait<G, E> TextEvent:
    fun text_event(G game, TextView view, E event) -> Bool

fun<G, A, Args...> text_event(G game, TextView view, OnClick<A, Args...> event) -> Bool:
    let move : A
    return text_binding(game, view, move, event, false)

fun<G, A, Args...> text_event(G game, TextView view, OnRightClick<A, Args...> event) -> Bool:
    let move : A
    return text_binding(game, view, move, event, true)

fun<G, E> text_handlers(G game, TextView view, E events) -> Bool:
    let before = view.count
    for handler of events:
        if handler is TextEvent<G>:
            text_event(game, view, handler)
            if view.handled:
                return true
    return view.count != before

fun<G, E...> text_event(G game, TextView view, Events<E...> events) -> Bool:
    return text_handlers(game, view, events)

fun<G, C> path_events(G game, TextView view, C path):
    let handler : simulation_events(C)
    if handler is TextEvent<G>:
        text_event(game, view, handler)

fun<G, A> matches_arguments(G game, TextView view, A action) -> Bool:
    let paths : paths_type(Path<A>)
    for name, field, path of action, paths:
        using C = type(path)
        let source : argument(C)
        if source is TextArgument<G>:
            let expected = 0
            if !read_argument(game, view, source, expected):
                return false
            if field is Int:
                if field != expected:
                    return false
            else if number_in(field) != expected:
                return false
        else if !(source is OwnValue):
            return false
    return true

fun<G, K> text_buttons(G game, TextView view, K widget) -> String:
    let out : String
    for action of widget:
        if action is ApplicableTo<G>:
            if get_enumeration_errors(action).size() == 0:
                let choices = enumerate(action)
                for choice in choices:
                    if matches_arguments(game, view, choice):
                        if can apply(choice, game):
                            using Choice = type(choice)
                            view.layout.text(s(type_name(Choice)) + " "s + to_string(choice), true)
                            view.offer(false, ""s)
                            out = "buttons"s
                            if view.handled:
                                apply(choice, game)
                                return out
    return out
