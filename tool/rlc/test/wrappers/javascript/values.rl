# REQUIRES: has_wasm
# RUN: split-file %s %t
# RUN: %wasm_build %t/source.rl %t/out
# RUN: cp %t/test.mjs %t/out/test.mjs
# RUN: node %t/out/test.mjs | FileCheck %s

# Primitive values, structs and nested fields read and written from
# JavaScript. Int[2][3] holds three arrays of two integers.

#--- source.rl
cls Point:
    Int x
    Int y

cls Mixed:
    Byte b
    Int i
    Bool flag
    Float f
    Point point
    Point[2] points
    Int[2][3] grid

fun add(Int a, Int b) -> Int:
    return a + b

fun scale(Float a) -> Float:
    return a * 2.0

fun negate(Bool b) -> Bool:
    return !b

fun next(Byte b) -> Byte:
    return b + byte(1)

fun make_point(Int x, Int y) -> Point:
    let p : Point
    p.x = x
    p.y = y
    return p

fun sum(Point p) -> Int:
    return p.x + p.y

fun move(Point p, Int dx):
    p.x = p.x + dx

fun total(Mixed m) -> Int:
    let result = m.i + m.point.x + m.points[1].y
    let i = 0
    while i < 3:
        let j = 0
        while j < 2:
            result = result + m.grid[i][j]
            j = j + 1
        i = i + 1
    return result

#--- test.mjs
import createModule from "./module.mjs";
import * as rl from "./game.js";

await rl.load(createModule);

// CHECK: add 5
console.log("add", rl.add(2, 3));
// CHECK: large 9007199254740991
console.log("large", rl.add(9007199254740990, 1));
// CHECK: negative -7
console.log("negative", rl.add(-10, 3));
// CHECK: bigint 12
console.log("bigint", rl.add(5n, 7n));
// CHECK: overflow RangeError
try { rl.add(9007199254740991, 1); } catch (e) { console.log("overflow", e.constructor.name); }
// CHECK: unsafe argument RangeError
try { rl.add(2 ** 60, 1); } catch (e) { console.log("unsafe argument", e.constructor.name); }
// CHECK: big bigint RangeError
try { rl.add(2n ** 70n, 1n); } catch (e) { console.log("big bigint", e.constructor.name); }
// CHECK: fraction TypeError
try { rl.add(1.5, 1); } catch (e) { console.log("fraction", e.constructor.name); }
// CHECK: scale 5 -Infinity NaN
console.log("scale", rl.scale(2.5), rl.scale(-Infinity), rl.scale(NaN));
// CHECK: negative zero true
console.log("negative zero", Object.is(rl.scale(-0), -0));
// CHECK: negate false true
console.log("negate", rl.negate(true), rl.negate(false));
// CHECK: bool TypeError
try { rl.negate(1); } catch (e) { console.log("bool", e.constructor.name); }
// CHECK: byte 8 0 -127
console.log("byte", rl.next(7), rl.next(-1), rl.next(-128));
// Bytes are signed, but unsigned values up to 255 are accepted and wrap
// CHECK: unsigned byte -55
console.log("unsigned byte", rl.next(200));
// CHECK: byte range RangeError
try { rl.next(256); } catch (e) { console.log("byte range", e.constructor.name); }
// CHECK: arguments TypeError
try { rl.add(1); } catch (e) { console.log("arguments", e.constructor.name); }

const p = rl.make_point(3, 4);
// CHECK: point 3 4 7 true
console.log("point", p.x, p.y, rl.sum(p), p.owned);
rl.move(p, 10);
// CHECK: moved 13
console.log("moved", p.x);
p.y = -2;
// CHECK: assigned 11
console.log("assigned", rl.sum(p));

const fresh = new rl.Point();
// CHECK: fresh 0 0
console.log("fresh", fresh.x, fresh.y);

const m = new rl.Mixed();
m.b = 3;
m.i = 100;
m.flag = true;
m.f = 0.25;
m.point.x = 5;
m.points.at(1).y = 7;
m.grid.at(2).set(1, 1000);
m.grid.at(0).set(0, 1);
// CHECK: mixed 3 100 true 0.25 5 7
console.log("mixed", m.b, m.i, m.flag, m.f, m.point.x, m.points.at(1).y);
// CHECK: total 1113
console.log("total", rl.total(m));
// CHECK: grid 1,0 0,0 0,1000
console.log("grid", m.grid.toArray().map((row) => row.toArray()).join(" "));
// CHECK: lengths 2 3 2
console.log("lengths", m.points.length, m.grid.length, m.grid.at(0).length);
// CHECK: out of range RangeError
try { m.points.at(2); } catch (e) { console.log("out of range", e.constructor.name); }

// assigning a struct field copies the value
const other = rl.make_point(40, 50);
m.point = other;
other.x = 0;
// CHECK: copied 40 50
console.log("copied", m.point.x, m.point.y);
m.points.set(0, other);
// CHECK: set element 0 50
console.log("set element", m.points.at(0).x, m.points.at(0).y);

// views follow their parent and do not own memory
const view = m.point;
// CHECK: view false
console.log("view", view.owned);
m.point.x = 41;
// CHECK: view sees 41
console.log("view sees", view.x);
// CHECK: view dispose RLError
try { view.dispose(); } catch (e) { console.log("view dispose", e.constructor.name); }

// clones are independent
const copy = m.clone();
copy.point.x = 0;
// CHECK: clone 41 0 true
console.log("clone", m.point.x, copy.point.x, copy.owned);

m.dispose();
m.dispose();
// CHECK: disposed true DisposedError
try { view.x; } catch (e) { console.log("disposed", m.disposed, e.constructor.name); }
// CHECK: wrong type TypeError
try { rl.sum(copy); } catch (e) { console.log("wrong type", e.constructor.name); }
