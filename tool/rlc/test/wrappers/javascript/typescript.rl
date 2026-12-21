# REQUIRES: has_wasm, has_tsc
# RUN: split-file %s %t
# RUN: %wasm_build --module-declarations %t/source.rl %t/out
# RUN: cp %t/test.mts %t/out/test.mts
# RUN: %tsc --noEmit false --outDir %t/out %t/out/test.mts
# RUN: node %t/out/test.mjs | FileCheck %s
# RUN: not grep -w any %t/out/game.d.ts

# The declarations type check a strict TypeScript program that uses the
# wrapper, and reject misuses marked with @ts-expect-error: tsc fails if a
# marked line type checks.

#--- source.rl
import string
import collections.vector
import bounded_arg

enum Color:
    red
    green

cls Point:
    Int x
    Float weight
    Bool visible
    String label
    Color color
    Int[2] pair
    Vector<Int> history

using Value = Point | Int

act game(ctx Int total) -> Game:
    frm points : Point
    while true:
        act move(BInt<0, 4> amount) { amount.value != 3 }
            total = total + amount.value
            points.x = points.x + amount.value

fun label(Point p) -> String:
    return p.label

fun describe(Value value) -> Int:
    if value is Int:
        return value
    return -1

fun push(Point p, Int value):
    p.history.append(value)

#--- test.mts
import createModule from "./module.mjs";
import * as rl from "./game.js";

await rl.load(createModule);

{
  using point = new rl.Point();
  point.x = 3;
  point.x = 4n;
  point.weight = 0.5;
  point.visible = true;
  point.label = "here";
  point.color = "green";
  point.pair = [1, 2];
  const x: number = point.x;
  const label: string = rl.label(point);
  const color: "red" | "green" = point.color.name;
  const pair: number[] = point.pair.toArray();
  rl.push(point, 5);
  const history: number[] = point.history.toArray();
  // CHECK: point 4 here green 1,2 5
  console.log("point", x, label, color, pair.join(","), history.join(","));

  const value: rl.Value = rl.Value.from(7);
  const kind: "Point" | "Int" = value.kind;
  const asInt: number | undefined = value.as("Int");
  // CHECK: value Int 7 7
  console.log("value", kind, asInt, rl.describe(value));

  const total: rl.Ref<number> = { value: 0 };
  using game = rl.game(total);
  game.move(total, 2);
  const allowed: boolean = game.can_move(total, 3);
  // CHECK: game 2 2 false
  console.log("game", total.value, game.points.x, allowed);
  try {
    game.move(total, 3);
  } catch (error) {
    // CHECK: precondition true
    console.log("precondition", error instanceof rl.PreconditionError);
  }

}
// misuses the declarations reject, never called
function rejected(point: rl.Point, game: rl.Game, total: rl.Ref<number>, value: rl.Value) {
  // @ts-expect-error a string is not an Int
  point.x = "3";
  // @ts-expect-error Color has no blue
  point.color = "blue";
  // @ts-expect-error a Point is not a Color
  point.color = point;
  // @ts-expect-error bounded integers are not booleans
  game.move(total, true);
  // @ts-expect-error label takes one argument
  rl.label(point, point);
  // @ts-expect-error the kinds of Value are Point and Int
  value.is("Float");
  // @ts-expect-error label returns a string
  const wrong: number = rl.label(point);
  // @ts-expect-error views cannot be created
  new rl.RLArray();
}

// CHECK: disposed
console.log("disposed");
