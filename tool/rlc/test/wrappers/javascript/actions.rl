# REQUIRES: has_wasm
# RUN: split-file %s %t
# RUN: %wasm_build %t/source.rl %t/out
# RUN: cp %t/test.mjs %t/out/test.mjs
# RUN: node %t/out/test.mjs | FileCheck %s

# Actions started and played from JavaScript: frame variables, subactions,
# context arguments, preconditions and copies taken mid-game.

#--- source.rl
act round(ctx Int score, frm Int limit) -> Round:
    frm moves = 0
    while moves != limit:
        actions:
            act add(Int amount) { amount > 0 }
                score = score + amount
            act double()
                score = score * 2
        moves = moves + 1

act game() -> Game:
    frm score = 0
    frm turn = 0
    act pick(frm Int target) { target > 0 }
    while turn != 2:
        subaction*(score) current = round(score, target)
        turn = turn + 1
    act finish()

act counter(ctx Int total) -> Counter:
    frm steps = 0
    while true:
        act step(Int amount) { amount < 10 }
            total = total + amount
            steps = steps + 1

#--- test.mjs
import createModule from "./module.mjs";
import * as rl from "./game.js";

await rl.load(createModule);

const game = rl.game();
// CHECK: start 0 0 false
console.log("start", game.score, game.turn, game.is_done());
// CHECK: can pick false true
console.log("can pick", game.can_pick(0), game.can_pick(2));
// CHECK: precondition PreconditionError true
try { game.pick(0); } catch (e) { console.log("precondition", e.constructor.name, e instanceof rl.RLError); }
game.pick(2);
// CHECK: can add false true false
console.log("can add", game.can_add(0), game.can_add(5), game.can_pick(3));
// CHECK: out of order PreconditionError
try { game.pick(3); } catch (e) { console.log("out of order", e.constructor.name); }
game.add(5);
const copy = game.clone();
copy.double();
// CHECK: copy 10 1
console.log("copy", copy.score, copy.turn);
game.add(1);
// CHECK: game 6 0 1
console.log("game", game.score, game.current.moves, game.turn);
copy.double();
copy.add(1);
copy.finish();
// CHECK: done true false 2
console.log("done", copy.is_done(), game.is_done(), copy.turn);
// CHECK: finished PreconditionError
try { copy.add(1); } catch (e) { console.log("finished", e.constructor.name); }
game.add(3);
// CHECK: game 9 1
console.log("game", game.score, game.current.moves);

// the context argument is passed on every call, a Ref receives its new value
const total = { value: 0 };
const counter = rl.counter(total);
// CHECK: counter 0 0
console.log("counter", counter.steps, total.value);
counter.step(total, 4);
counter.step(total, 5);
// CHECK: steps 2 9
console.log("steps", counter.steps, total.value);
// CHECK: can step true false
console.log("can step", counter.can_step(total, 9), counter.can_step(total, 10));
// CHECK: step precondition PreconditionError 9
try { counter.step(total, 10); } catch (e) { console.log("step precondition", e.constructor.name, total.value); }
// a plain number works when the new value is not needed
counter.step(100, 1);
// CHECK: plain number 3 9
console.log("plain number", counter.steps, total.value);

