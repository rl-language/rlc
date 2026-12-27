# REQUIRES: has_wasm
# RUN: split-file %s %t
# RUN: %wasm_build %t/source.rl %t/out
# RUN: cp %t/test.mjs %t/out/test.mjs
# RUN: node %t/out/test.mjs | FileCheck %s
# RUN: FileCheck %s --check-prefix=DECL < %t/out/game.d.ts

# Names that are reserved in JavaScript or that would hide members of the
# wrapper get a trailing underscore. length only clashes in vectors. Overloads are chosen by the types of
# the arguments, and functions return arrays and structs by value.

# DECL: export declare class Weird extends RLValue {
# DECL: get length(): number;
# DECL: get name(): number;
# DECL: dispose_(): number;
# DECL: static name_(): Keyword;
# DECL: export declare class default_ extends RLValue {
# DECL: export declare class string_ extends RLValue {
# DECL: export declare function then_(): number;
# DECL: export declare function typeof_(x: number | bigint | Ref<number>): number;

#--- source.rl
import collections.vector

cls Weird:
    Int length
    Int constructor
    Int name
    Int kind
    Int new
    Int then

    fun dispose() -> Int:
        return self.length + 1

    fun clone(Int x) -> Int:
        return x * 2

enum Keyword:
    name
    length
    prototype
    constructor

cls default:
    Int value

# a type of TypeScript
cls string:
    Int size

# import() would take the module for a promise
fun then() -> Int:
    return 8

fun typeof(Int x) -> Int:
    return x + 1

fun pick(Int x) -> Int:
    return 1

fun pick(Float x) -> Int:
    return 2

fun pick(Bool x) -> Int:
    return 3

fun pick(Weird x) -> Int:
    return 4

fun pick(Int x, Int y) -> Int:
    return 5

fun<T> same(T x) -> T:
    return x

fun use_templates() -> Int:
    return same(1) + int(same(1.0))

fun squares() -> Int[4]:
    let result : Int[4]
    let i = 0
    while i < 4:
        result[i] = i * i
        i = i + 1
    return result

fun sum(Int[4] values) -> Int:
    return values[0] + values[1] + values[2] + values[3]

fun increment(Int x):
    x = x + 1

fun nothing():
    return

#--- test.mjs
import createModule from "./module.mjs";
import * as rl from "./game.js";

await rl.load(createModule);

const weird = new rl.Weird();
weird.length = 4;
weird.constructor_ = 5;
weird.name = 6;
weird.kind = 7;
weird.new = 8;
weird.then_ = 9;
// CHECK: fields 4 5 6 7 8 9 true
console.log("fields", weird.length, weird.constructor_, weird.name, weird.kind, weird.new, weird.then_, weird.constructor === rl.Weird);
// CHECK: methods 5 6
console.log("methods", weird.dispose_(), weird.clone_(3));
// the wrapper members still work
const copy = weird.clone();
weird.dispose();
// CHECK: wrapper members 4 true
console.log("wrapper members", copy.length, weird.disposed);
// a value with a then method would be awaited as a promise
// CHECK: await true
console.log("await", (await copy) === copy);

// CHECK: enum name length prototype
console.log("enum", rl.Keyword.name_().name, rl.Keyword.length_().name, rl.Keyword.prototype_().name);
// CHECK: class names Keyword default_
console.log("class names", rl.Keyword.name, rl.default_.name);
// CHECK: reserved 3
console.log("reserved", rl.typeof_(2));

// CHECK: more reserved 1 constructor 8 function
console.log("more reserved", Object.assign(new rl.string_(), { size: 1 }).size, rl.Keyword.constructor_().name, rl.then_(), typeof (await import("./game.js")).load);

// CHECK: overloads 1 2 3 4 5 1
console.log("overloads", rl.pick(1), rl.pick(1.5), rl.pick(true), rl.pick(copy), rl.pick(1, 2), rl.pick(7n));
// CHECK: no overload TypeError pick expects
try { rl.pick("x"); } catch (e) { console.log("no overload", e.constructor.name, e.message.split(" ").slice(0, 2).join(" ")); }
// each instance of a template is an overload
// CHECK: templates 1 1.5
console.log("templates", rl.same(1), rl.same(1.5));

const squares = rl.squares();
// CHECK: array result 0,1,4,9 4 14
console.log("array result", squares.toArray().join(","), squares.length, rl.sum(squares));
// CHECK: array argument 10
console.log("array argument", rl.sum([1, 2, 3, 4]));
// CHECK: array length TypeError
try { rl.sum([1, 2, 3]); } catch (e) { console.log("array length", e.constructor.name); }
// CHECK: void undefined
console.log("void", rl.nothing());
const counter = { value: 41 };
rl.increment(counter);
// CHECK: by reference 42
console.log("by reference", counter.value);
