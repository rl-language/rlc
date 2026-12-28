# RUN: rlc %S/tic_tac_toe_ui.rl %s -i %stdlib -i %S/.. --interpret=play_text -o %t
# RUN: FileCheck %s --input-file %t
# RUN: rlc %S/tic_tac_toe_ui.rl %s -i %stdlib -i %S/.. --interpret=play_text -o %t.repeat
# RUN: diff %t %t.repeat
# RUN: rlc %S/computed_collection.rl %s -i %stdlib --interpret=play_text -o %t
# RUN: FileCheck %s --check-prefix=LIST --input-file %t
# RUN: rlc %S/private_turns.rl %s -i %stdlib --interpret=views -o %t
# RUN: FileCheck %s --check-prefix=CARDS --input-file %t
# UNSUPPORTED: interpret

# CHECK: board: player 1
# CHECK-NEXT: . . .
# CHECK-NEXT: . . .
# CHECK-NEXT: . . .
# CHECK-NEXT: score: 10
# CHECK: Move 1: mark {x: 1, y: 2}
# CHECK-NEXT: board: player 2
# CHECK-NEXT: . . .
# CHECK-NEXT: . . .
# CHECK-NEXT: . X .
# CHECK: Move 7:
# CHECK: X X X
# CHECK-NEXT: score: 3
# CHECK-NEXT: Game over

# LIST: [2]
# LIST: Move 1: take_one
# LIST-NEXT: [1]
# LIST: Move 2: take_one
# LIST-NEXT: [0]
# LIST-NEXT: Game over

import ui.text
import rng

fun views() -> Int:
    let game = play()
    print(render_text(game))
    print(render_text(game, 0))
    print(render_text(game, 1))
    return 0

# CARDS: Face down Face down
# CARDS-NEXT: <ActionButtons>
# CARDS-NEXT: Your card: 7 Face down
# CARDS-NEXT: <ActionButtons>
# CARDS-NEXT: Face down Your card: 3

# Prints the initial view and the view after each legal move.
# Returns 0 on completion, 1 when stuck or enumeration fails and 2 at the move limit.
fun play_text() -> Int:
    let game = play()
    let random : RNG
    random.set_seed(42)
    let cache : ActionGroupCache<ResumptionGameAction, AnyGameAction>
    let moves = 0
    print(render_text(game))
    let action : AnyGameAction
    if !game.is_done() and !print_enumeration_errors(action):
        return 1
    while !game.is_done():
        if moves >= 100:
            print("Move limit reached")
            return 2
        ref choices = cache.get(game.resume_index)
        let legal : Vector<Int>
        let i = 0
        while i < choices.size():
            if can apply(choices.get(i), game):
                legal.append(i)
            i = i + 1
        if legal.size() == 0:
            print("No legal move")
            return 1
        let index = legal.get(random.randint(0, legal.size()))
        ref move = choices.get(index)
        moves = moves + 1
        print("\nMove "s + to_string(moves) + ": "s + to_string(move))
        apply(move, game)
        print(render_text(game))
    print("Game over")
    return 0
