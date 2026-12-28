# REQUIRES: has_wasm
# RUN: split-file %s %t
# RUN: %wasm_build %t/source.rl %t/out --entry=learn
# RUN: cp %t/test.mjs %t/out/test.mjs
# RUN: node %t/out/test.mjs > %t/javascript.txt
# RUN: rlc %t/source.rl --entry=learn -i %stdlib -o %t/native%exeext
# RUN: %t/native%exeext > %t/native.txt
# RUN: diff %t/native.txt %t/javascript.txt
# RUN: FileCheck %s < %t/javascript.txt

# A game played through the machine learning helpers of the wrapper, the
# action alternatives of @classes, enumerate, can apply, apply and the
# observation tensor, makes the same moves as the native program with the
# same seed.

# CHECK: put {slot: 3, value: 6}
# CHECK: turn: 1}
# CHECK: turn: 6}
# CHECK: end {}

#--- source.rl
import action
import observation
import action
import string
import serialization.print

@classes
act play() -> Game:
    frm board : BInt<0, 10>[4]
    frm turn = 0
    while turn < 6:
        actions:
            act put(BInt<0, 4> slot, BInt<0, 10> value) { board[slot.value].value == 0 }
                board[slot.value] = value
            act clear(BInt<0, 4> slot)
                board[slot.value].value = 0
        turn = turn + 1
    act end()

fun get_current_player(Game g) -> Int:
    return 0

fun score(Game g, Int player_id) -> Float:
    return 0.0

fun get_num_players() -> Int:
    return 1

fun main() -> Int:
    let game = play()
    let any : AnyGameAction
    let moves = enumerate(any)
    let seed = 7
    while !game.is_done():
        seed = (seed * 1103515245 + 12345) % 2147483648
        let start = seed % moves.size()
        let i = 0
        while i < moves.size():
            let candidate = moves[(start + i) % moves.size()]
            if can apply(candidate, game):
                print(to_string(candidate))
                apply(candidate, game)
                i = moves.size()
            i = i + 1
        print(to_string(game))
        let tensor = to_observation_tensor(game, 0)
        let total = 0.0
        let j = 0
        while j < tensor.size():
            total = total + tensor[j] * float(j + 1)
            j = j + 1
        print(to_string(total))
    return 0

#--- test.mjs
import createModule from "./module.mjs";
import * as rl from "./game.js";

await rl.load(createModule);

const game = rl.play();
const moves = rl.enumerate(new rl.AnyGameAction());
let seed = 7n;
while (!game.is_done()) {
  seed = (seed * 1103515245n + 12345n) % 2147483648n;
  const count = BigInt(moves.length);
  const start = seed % count;
  for (let i = 0n; i < count; i++) {
    const candidate = moves.at(Number((start + i) % count));
    if (rl.can_apply(candidate, game)) {
      rl.print(rl.to_string(candidate));
      rl.apply(candidate, game);
      break;
    }
  }
  rl.print(rl.to_string(game));
  const tensor = rl.to_observation_tensor(game, 0);
  let total = 0;
  tensor.toArray().forEach((value, index) => (total += value * (index + 1)));
  rl.print(total.toFixed(6));
}
