# RUN: split-file %s %t
# RUN: rlc %t/app.rl -i %stdlib -o %t/main 2>&1 | FileCheck %s
# RUN: %t/main%exeext
# RUN: rlc %t/app.rl -i %stdlib --interpret 2>&1 | FileCheck %s

#--- backend.rl
import collections.vector

cls<Source, Fields...> Container:
    Fields elements...

cls<T> ListView:
    T element

fun original_fields(type T) -> type:
    let fields = field_types(T)
    return Container<T, fields...>

fun view(type T) -> type:
    let fields = field_types(T)
    return Container<T, view(fields)...>

fun<T> view(type<Vector<T>> V) -> type:
    return ListView<view(T)>

#--- app.rl
import backend

cls Player:
    Int score

cls Game:
    Vector<Vector<Player>> players
    Player winner

cls Label:
    Int width

fun view(type<Player> T) -> type:
    return Label

fun main() -> Int:
    # CHECK: remark: Container<Player, Int>
    static_print(original_fields(Player))
    # CHECK: remark: Container<Game, ListView<ListView<Label>>, Label>
    static_print(view(Game))
    let ui : view(Game)
    ui.elements_0.element.element.width = 3
    return ui.elements_0.element.element.width - 3
