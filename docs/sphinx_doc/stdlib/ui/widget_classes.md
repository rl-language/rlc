# widget_classes.rl

## Class Child

```text
 A child as its parent holds it: the attribute that holds it, its class,
 and the fields that lead from the value of the parent to its own, as
 "turn_count.value", or "" for the same value.
```

### Fields
- `String attribute`
- `String name`
- `String access`

## Class Emitted

```text
 A widget: its class, declared, or still to declare with base and body.
```

### Fields
- `Child child`
- `Bool pending`
- `String base`
- `String body`
- `String caption`

## Class Emitter

### Fields
- `L language`
- `UIScope<G> scope`
- `String module`
- `Vector<String> keys`
- `Vector<String> names`
- `Vector<String> elements`
- `Vector<Vector<String>> element_fields`

## Class PathSteps

### Fields
- `Steps... steps`

## Free Functions

- **Function**: `widget_class(String base, String body, String attribute) -> Emitted`
- **Function**: `upper(Byte c) -> Byte`

```text
 ---- names
```

- **Function**: `lower(Byte c) -> Byte`
- **Function**: `camel_case(String text) -> String`

```text
 EndMove for "End move" or "end_move"
```

- **Function**: `snake_case(String text) -> String`

```text
 end_move for "End move"
```

- **Function**: `short_name(StringLiteral name) -> String`

```text
 the name of a type up to its template arguments: Cell for Cell<3, [...]>
```

- **Function**: `step_name<Name : StringLiteral>(PathField<Name> step) -> StringLiteral`
- **Function**: `path_name<P>(P path) -> String`

```text
 BoardSlots for Game.board.slots[i0][i1], the root type without fields
```

- **Function**: `path_text<P>(P path) -> String`

```text
 Game.board.slots[i0][i1]
```

- **Function**: `joined(String first, String second) -> String`

```text
 "turn_count.value" for the field turn_count followed by value
```

- **Function**: `named<G, L : Language>(Emitter<G, L> out, String name) -> Bool`

```text
 ---- declaring classes
```

- **Function**: `declare<G, L : Language>(Emitter<G, L> out, Emitted widget, String suggested, String doc) -> Emitted`

```text
 The class of widget: an existing class with the same base and body, or a
 new one named suggested.
```

- **Function**: `widget_classes<T, L : Language>(T game, L language) -> String`

```text
 The module of the classes of the interface of game.
```

- **Function**: `class_widget<T, G, L : Language, C, P>(T value, Emitter<G, L> out, String expr, Cursor<C, P> pending) -> Emitted`

```text
 expr is the value as the language reads it from the root, which the
 arguments of clicks that read fields of elements need
```

- **Function**: `class_simulation<K, V, G, L : Language, C, P>(K kind, V value, Emitter<G, L> out, String expr, Cursor<C, P> pending) -> Emitted`

```text
 Enter a new simulation value even when an explicit child overrides to_scene.
```

- **Function**: `class_kind<V, K, G, L : Language, C, P>(K kind, V value, Emitter<G, L> out, String expr, Cursor<C, P> pending) -> Emitted`

```text
 The widget of kind with the clicks on it, declared under a name made of
 its caption or the path it shows, and its kind.
```

- **Function**: `class_child<Ctx, V, K, G, L : Language, P>(K kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `argument<G, L : Language>(Emitter<G, L> out, StringLiteral location, BindingExpression expr) -> String`

```text
 ---- clicks
 The code of an argument of a click, whose event errors point at.
```

- **Function**: `terms_code<G, L : Language>(Emitter<G, L> out, StringLiteral location, BindingExpression expr, Int begin, Int end) -> String`

```text
 The sum of the terms of expr from begin to end: constants, indices a path
 captured, fields of the elements it captured, the value of a selection or
 what a function returns.
```

- **Function**: `can_be_missing(BindingExpression expr) -> Bool`

```text
 whether the argument has no value at times, as a selection
```

- **Function**: `clicks_of<G, L : Language>(Emitter<G, L> out, Vector<ResolvedClick> clicks) -> String`

```text
 The buttons of a widget and the method that builds what a click does,
 followed by the method that tells whether it is selected when a click
 selects it.
```

- **Function**: `button_class<G, L : Language>(Emitter<G, L> out, String title, Vector<ResolvedClick> clicks, String doc) -> Emitted`

```text
 ---- for the generators of games

 A game can show a kind of its own by declaring it and an overload of
 widget_of for it, which returns the widget of a class built with these
 functions and the templates of the language, as that of ActionButtons
 does.
 A button showing title that makes clicks, declared under a name made of
 the title.
```

- **Function**: `contains(Vector<String> names, String name) -> Bool`
- **Function**: `trimmed(String text) -> String`
- **Function**: `widget_of<T : Text, V, G, L : Language, P>(Label<T> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted`

```text
 ---- leaves
```

- **Function**: `widget_of<Count : Int, Faces, V, G, L : Language, P>(Cell<Count, Faces> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted`
- **Function**: `widget_of<V, G, L : Language, P, Title : StringLiteral, Handlers>(Button<Title, Handlers...> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted`
- **Function**: `append_buttons<G, L : Language, A>(Emitter<G, L> out, A action, Vector<Emitted> widgets)`
- **Function**: `append_buttons<G, L : Language, A, C>(Emitter<G, L> out, A action, C path, String doc, Vector<Emitted> widgets)`
- **Function**: `action_widget<K, A, G, L : Language>(K kind, A action, Emitter<G, L> out, StringLiteral location) -> Child`

```text
 The widget of kind showing action. Errors in it point at location.
```

- **Function**: `widget_of<V, G, L : Language, P, Actions>(ActionButtons<Actions...> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted`
- **Function**: `widget_of<V, G, L : Language, P, Actions>(LegalButtons<Actions...> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted`
- **Function**: `widget_of<V, G, L : Language, P, A, X : Function, Y : Function, K>(ActionSpots<A, X, Y, K> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted`
- **Function**: `widget_of<Title : StringLiteral, V, G, L : Language, P>(Caption<Title> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted`
- **Function**: `widget_of<V, G, L : Language, P>(Unseen kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted`
- **Function**: `widget_of<C : Circle, V, G, L : Language, P>(Ring<C> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted`
- **Function**: `widget_of<File : StringLiteral, Width : Int, Height : Int, V, G, L : Language, P>(Picture<File, Width, Height> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted`
- **Function**: `widget_of<Pattern : StringLiteral, Width : Int, Height : Int, V, G, L : Language, P>(PictureOf<Pattern, Width, Height> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted`
- **Function**: `widget_of<V, G, L : Language, P>(EnumLabel kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted`
- **Function**: `children_of(Vector<Emitted> widgets) -> Vector<Child>`

```text
 ---- containers of children that show the value or a field of it
 the children, with attributes made distinct
```

- **Function**: `kinds_of<Ctx, V, G, L : Language, P, K>(K kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Vector<Child>`
- **Function**: `widget_of<Ctx, V, G, L : Language, P, Kinds>(Column<Kinds...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `widget_of<Ctx, V, G, L : Language, P, Kinds>(Row<Kinds...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `widget_of<Ctx, V, G, L : Language, P, Kinds>(Layers<Kinds...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `titled<G, L : Language>(Emitter<G, L> out, String title, Child child) -> Emitted`
- **Function**: `widget_of<Ctx, V, G, L : Language, P, Title : StringLiteral, K>(Titled<Title, K> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `widget_of<Ctx, V, G, L : Language, P, S : Sizes, K>(Style<S, K> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `widget_of<Ctx, V, G, L : Language, P, K, Handlers>(WithEvents<K, Handlers...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `asks_game<G, L : Language, V, F : Function>(Emitter<G, L> out, V value, Call<F> asked) -> Bool`

```text
 ---- children shown by what a function returns, and to one player
 whether F takes the whole game instead of the shown value
```

- **Function**: `one_or_other<G, L : Language>(Emitter<G, L> out, StringLiteral name, Vector<Child> children) -> Vector<Child>`

```text
 the children of a kind that shows the first or the second
```

- **Function**: `widget_of<Ctx, V, G, L : Language, P, F : Function, K, Otherwise>(When<F, K, Otherwise...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `widget_of<Ctx, V, G, L : Language, P, K, Otherwise>(OwnerOnly<K, Otherwise...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `widget_of<Ctx, V, G, L : Language, P, F : Function, K>(Computed<F, K> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `widget_of<Ctx, V, G, L : Language, P, Name : StringLiteral, Kinds>(Field<Name, Kinds...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`

```text
 A field is not a widget: its parent passes the field to the widget of
 the field.
```

- **Function**: `widget_of<Ctx, V, G, L : Language, P, Kinds>(Fields<Kinds...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`

```text
 Each field but the frame's resume index after its name, in a column.
```

- **Function**: `widget_of<Ctx, V, G, L : Language, P, Count : Int, Names>(NamedFields<Count, Names> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`

```text
 The fields Names, as Fields shows them.
```

- **Function**: `titled_field<F, G, L : Language, C, P>(F field, Emitter<G, L> out, String expr, String name, Cursor<C, P> pending) -> Emitted`
- **Function**: `class_element<Ctx, G, L : Language, P, K, T>(K kind, T element, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`

```text
 ---- collections
 The element of a collection at the next depth, with the kind given in
 kind if there is one, otherwise with the kind of its type.
```

- **Function**: `item_of<Ctx, G, L : Language, P, K, T>(K kind, T element, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Child`
- **Function**: `widget_of<Ctx, G, L : Language, P, T, N : Int, C : Int, Kinds>(Grid<C, Kinds...> kind, T[N] value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `widget_of<Ctx, G, L : Language, P, T, Columns : Int, Rows : Int>(Grid2D kind, T[Columns][Rows] value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `list_widget<Ctx, G, L : Language, P, T, K>(K kind, T element, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `widget_of<Ctx, G, L : Language, P, T, M : Int, Kinds>(List<Kinds...> kind, BoundedVector<T, M> value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `widget_of<Ctx, G, L : Language, P, T, Kinds>(List<Kinds...> kind, Vector<T> value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `widget_of<Ctx, G, L : Language, P, T, N : Int, Kinds>(List<Kinds...> kind, T[N] value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `scatter_widget<Ctx, G, L : Language, P, T, X : StringLiteral, Y : StringLiteral, Kinds>(Scatter<X, Y, Kinds...> kind, T element, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `widget_of<Ctx, G, L : Language, P, T, M : Int, X : StringLiteral, Y : StringLiteral, Kinds>(Scatter<X, Y, Kinds...> kind, BoundedVector<T, M> value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `widget_of<Ctx, G, L : Language, P, T, X : StringLiteral, Y : StringLiteral, Kinds>(Scatter<X, Y, Kinds...> kind, Vector<T> value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `widget_of<Ctx, G, L : Language, P, T, N : Int, X : StringLiteral, Y : StringLiteral, Kinds>(Scatter<X, Y, Kinds...> kind, T[N] value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `placed_widget<Ctx, G, L : Language, P, T, X : Function, Y : Function, Kinds>(Placed<X, Y, Kinds...> kind, T element, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `widget_of<Ctx, G, L : Language, P, T, M : Int, X : Function, Y : Function, Kinds>(Placed<X, Y, Kinds...> kind, BoundedVector<T, M> value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `widget_of<Ctx, G, L : Language, P, T, X : Function, Y : Function, Kinds>(Placed<X, Y, Kinds...> kind, Vector<T> value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`
- **Function**: `widget_of<Ctx, G, L : Language, P, T, N : Int, X : Function, Y : Function, Kinds>(Placed<X, Y, Kinds...> kind, T[N] value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted`

## Traits

## Trait FieldStep

- **Function**: `step_name(T step) -> StringLiteral`

## Trait Language

```text
 ---- the language of a backend
 What a backend writes for each kind, and how it reads the game. In
 click_body, optional tells which arguments can be missing, as a selection
 is while nothing is selected. function_call calls a function of the game
 with the game and arguments, and is missing when it cannot be called or
 one of them is missing. selection_method is the method of a
 widget a Select click selects, which tells whether the selection name
 holds value, and selection_value the value selected under name.
 choice_value is the value of a free argument that a target of ActionSpots
 stands for. asking_body is a widget that shows its children by what a
 function returns for the value, or for the whole game. face_body is a
 button showing content, a widget that receives action, whose argument field
 has the value of the button when field is not empty.
```

- **Function**: `root_value(L language) -> String`
- **Function**: `index_value(L language, Int position) -> String`
- **Function**: `array_element(L language, String array, String index) -> String`
- **Function**: `vector_element(L language, String vector, String index) -> String`
- **Function**: `read_number(L language, String value) -> String`
- **Function**: `class_text(L language, String name, String base, String doc, String body) -> String`
- **Function**: `class_separator(L language) -> String`
- **Function**: `module_text(L language, String declared, Child root) -> String`
- **Function**: `label_body(L language, StringLiteral prefix, StringLiteral method, StringLiteral suffix) -> String`
- **Function**: `cell_body(L language, Vector<Face> faces, Int first) -> String`
- **Function**: `button_body(L language, String title) -> String`
- **Function**: `enum_body(L language, Vector<String> names) -> String`
- **Function**: `container_body(L language, Vector<Child> children) -> String`
- **Function**: `titled_body(L language, String title, Child child) -> String`
- **Function**: `styled_body(L language, Sizes sizes, Vector<Child> children) -> String`
- **Function**: `grid_body(L language, Int columns, Int count, Child item) -> String`
- **Function**: `list_body(L language, Child item) -> String`
- **Function**: `scatter_body(L language, String x, String y, Child item) -> String`
- **Function**: `click_body(L language, ResolvedClick click, Vector<String> arguments, Vector<Bool> optional) -> String`
- **Function**: `clicks_body(L language, Vector<Int> buttons, Vector<String> clicks) -> String`
- **Function**: `selection_method(L language, String name, String value) -> String`
- **Function**: `selection_value(L language, String name) -> String`
- **Function**: `function_call(L language, String name, Vector<String> arguments) -> String`
- **Function**: `choice_value(L language, Int position) -> String`
- **Function**: `ring_body(L language, Circle circle) -> String`
- **Function**: `picture_body(L language, StringLiteral file, Int width, Int height, Vector<String> names) -> String`
- **Function**: `asking_body(L language, StringLiteral function, Bool whole_game, Vector<Child> children) -> String`
- **Function**: `placed_body(L language, StringLiteral x, StringLiteral y, Child item) -> String`
- **Function**: `spots_body(L language, Vector<Int> lows, Vector<Int> highs, Child item) -> String`
- **Function**: `spot_body(L language, String x, String y, Child content) -> String`
- **Function**: `face_body(L language, Child content, StringLiteral action, String field, ArgumentBounds bounds, Int value) -> String`

## Trait ClassKind

```text
 ---- traversal
```

- **Function**: `widget_of(K kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted`
