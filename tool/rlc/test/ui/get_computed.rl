# RUN: rlc %s -i %stdlib --interpret=canvas -o %t.mjs
# RUN: FileCheck %s --input-file %t.mjs
# RUN: python %S/get_computed_test.py %pyscript %s %stdlib
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

# Get reads the elements of a list that a function returns.

import ui.scene

cls Mark:
    Int number

cls Marks:
    Vector<Mark> list

cls Near:
    Vector<Mark> list

cls Below:
    Vector<Mark> list

@classes
act play() -> Game:
    frm count = 3
    while count > 0:
        actions:
            act take(Int number)
                count = number
            act move(Int number)
                count = number
            act skip(Int number)
                count = number

fun numbers(Int first, Int count) -> Vector<Mark>:
    let result : Vector<Mark>
    for i in range(count):
        let mark : Mark
        mark.number = first + i
        result.append(mark)
    return result

fun of_game(Game game) -> Marks:
    let result : Marks
    result.list = numbers(10 * game.count, 2)
    return result

# about the value shown, and who looks
fun near_numbers(Int count, Int viewer) -> Near:
    let result : Near
    result.list = numbers(20 * count, 2)
    return result

fun below_numbers(Game game, Int step) -> Below:
    let result : Below
    result.list = numbers(step * game.count, 2)
    return result

using Numbers = List<Framed<Field<Mark.number, Label<Text{}>>>>

map to_scene:
    Game -> Row<
        Computed<of_game, Field<Marks.list, Numbers>>,
        Field<Game.count, Computed<near_numbers, Field<Near.list, Numbers>>>,
        ComputedFor<below_numbers, Field<Below.list, Numbers>, Constant<30>>
    >

map simulation_events:
    # CHECK: number = as_number(items(ask(state, "of_game", state.game).list)[this.indices[0]].number)
    for<I> Marks.list[I] -> OnClick<GameTake, Get<I, Mark.number>>
    # CHECK: number = as_number(items(ask(state, "near_numbers", state.game.count, state.viewer).list)[this.indices[0]].number)
    for<I> Near.list[I] -> OnClick<GameMove, Get<I, Mark.number>>
    # CHECK: number = as_number(items(resultOf(state, "below_numbers", 30).list)[this.indices[0]].number)
    for<I> Below.list[I] -> OnClick<GameSkip, Get<I, Mark.number>>
