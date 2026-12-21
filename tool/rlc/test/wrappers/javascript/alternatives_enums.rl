# REQUIRES: has_wasm
# RUN: split-file %s %t
# RUN: %wasm_build %t/source.rl %t/out
# RUN: cp %t/test.mjs %t/out/test.mjs
# RUN: node %t/out/test.mjs | FileCheck %s

# Alternatives report the kind of the member they hold and switch between
# members. Enums convert from their names and indexes.

#--- source.rl
import string
import collections.vector

enum Color:
    red
    green
    blue

    fun is_warm() -> Bool:
        return self.value == 0

cls Circle:
    Int radius

cls Square:
    Int side
    Color color

using Shape = Circle | Square | Int
using Nested = Shape | Byte | String

cls Canvas:
    Shape shape
    Nested nested
    Shape[2] shapes
    Color color

fun area(Shape shape) -> Int:
    if shape is Circle:
        return 3 * shape.radius * shape.radius
    if shape is Square:
        return shape.side * shape.side
    if shape is Int:
        return shape
    return -1

fun make_square(Int side) -> Shape:
    let square : Square
    square.side = side
    square.color = Color::green
    let shape : Shape
    shape = square
    return shape

fun describe(Nested nested) -> Int:
    if nested is Shape:
        return area(nested)
    if nested is Byte:
        return 1000
    if nested is String:
        return nested.size()
    return -1

fun next(Color color) -> Color:
    if color.value == 0:
        return Color::green
    if color.value == 1:
        return Color::blue
    return Color::red

fun index_of(Color color) -> Int:
    return color.value

fun set_circle(Shape shape, Int radius):
    let circle : Circle
    circle.radius = radius
    shape = circle

#--- test.mjs
import createModule from "./module.mjs";
import * as rl from "./game.js";

await rl.load(createModule);

const shape = rl.make_square(4);
// CHECK: kind Square true false
console.log("kind", shape.kind, shape.is("Square"), shape.is("Circle"));
// CHECK: as 4 green undefined
console.log("as", shape.as("Square").side, shape.as("Square").color.name, shape.as("Circle"));
// CHECK: area 16
console.log("area", rl.area(shape));
// CHECK: unknown kind TypeError
try { shape.is("Triangle"); } catch (e) { console.log("unknown kind", e.constructor.name); }

// the view of a member writes into the alternative
shape.as("Square").side = 5;
// CHECK: write member 25
console.log("write member", rl.area(shape));

// assigning a member changes the kind
rl.set_circle(shape, 2);
// CHECK: switched Circle 12
console.log("switched", shape.kind, rl.area(shape));
const circle = new rl.Circle();
circle.radius = 1;
shape.assign(circle);
// CHECK: assign member Circle 3
console.log("assign member", shape.kind, rl.area(shape));
shape.assign(7);
// CHECK: assign int Int 7 7
console.log("assign int", shape.kind, shape.as("Int"), rl.area(shape));

// a new alternative holds its first member
const fresh = new rl.Shape();
// CHECK: fresh Circle 0
console.log("fresh", fresh.kind, rl.area(fresh));

// alternatives made from members
// CHECK: from member Square 9 Int 11
const square = new rl.Square();
square.side = 3;
const fromSquare = rl.Shape.from(square);
console.log("from member", fromSquare.kind, rl.area(fromSquare), rl.Shape.from(11).kind, rl.area(11));
// CHECK: member argument 4
square.side = 2;
console.log("member argument", rl.area(square));

// nested alternatives
const canvas = new rl.Canvas();
// CHECK: nested Shape Circle
console.log("nested", canvas.nested.kind, canvas.nested.as("Shape").kind);
canvas.nested = "hello";
// CHECK: nested string String hello 5
console.log("nested string", canvas.nested.kind, canvas.nested.as("String"), rl.describe(canvas.nested));
canvas.nested = rl.make_square(6);
// CHECK: nested shape Shape Square 36
console.log("nested shape", canvas.nested.kind, canvas.nested.as("Shape").kind, rl.describe(canvas.nested));
canvas.shapes.set(1, rl.make_square(2));
// CHECK: shape array Circle Square
console.log("shape array", canvas.shapes.at(0).kind, canvas.shapes.at(1).kind);
const copy = canvas.clone();
canvas.nested = "changed";
// CHECK: clone Shape String
console.log("clone", copy.nested.kind, canvas.nested.kind);

// enums
const red = rl.Color.red();
// CHECK: enum red 0 true
console.log("enum", red.name, red.value, red.is_warm());
// CHECK: next green blue red
console.log("next", rl.next(red).name, rl.next("green").name, rl.next(2).name);
// CHECK: index 2
console.log("index", rl.index_of("blue"));
// CHECK: bad name TypeError
try { rl.next("purple"); } catch (e) { console.log("bad name", e.constructor.name); }
// CHECK: bad index TypeError
try { rl.next(3); } catch (e) { console.log("bad index", e.constructor.name); }
canvas.color = "blue";
// CHECK: field blue
console.log("field", canvas.color.name);
canvas.color.name = "green";
// CHECK: renamed green 1
console.log("renamed", canvas.color.name, canvas.color.value);
// CHECK: from name blue
console.log("from name", rl.Color.from("blue").name);
// CHECK: to string blue
console.log("to string", `${rl.Color.blue()}`);
