# REQUIRES: has_wasm
# RUN: split-file %s %t
# RUN: %wasm_build %t/source.rl %t/out
# RUN: cp %t/test.mjs %t/out/test.mjs
# RUN: node %t/out/test.mjs | FileCheck %s

# Strings convert to and from JavaScript strings, vectors expose their
# elements as views that stay valid while the vector grows.

#--- source.rl
import string
import collections.vector

cls Item:
    Int id
    String name

cls Inventory:
    Vector<Item> items
    Vector<Int> numbers
    String owner

fun greet(String name) -> String:
    let result = s("hello ")
    result.append(name)
    return result

fun length_of(String text) -> Int:
    return text.size()

fun echo(String text) -> String:
    return text

fun add_item(Inventory inventory, Int id, String name):
    let item : Item
    item.id = id
    item.name = name
    inventory.items.append(item)

fun count(Inventory inventory) -> Int:
    return inventory.items.size()

fun sum(Vector<Int> numbers) -> Int:
    let total = 0
    let i = 0
    while i < numbers.size():
        total = total + numbers[i]
        i = i + 1
    return total

fun range(Int n) -> Vector<Int>:
    let result : Vector<Int>
    let i = 0
    while i < n:
        result.append(i)
        i = i + 1
    return result

# template methods are in the wrapper only when the program uses them
fun instantiate(Vector<Item> items):
    let item = items.pop()
    items.erase(0)
    items.clear()
    items.empty()

#--- test.mjs
import createModule from "./module.mjs";
import * as rl from "./game.js";

await rl.load(createModule);

// CHECK: greet hello world string
const greeting = rl.greet("world");
console.log("greet", greeting, typeof greeting);
// CHECK: empty 0 ""
console.log("empty", rl.length_of(""), JSON.stringify(rl.echo("")));
// strings are UTF-8 in RL
// CHECK: utf8 6 3 "è€"
console.log("utf8", rl.length_of("caffè"), rl.length_of("€"), JSON.stringify(rl.echo("è€")));
// CHECK: quotes "a \"b\" 'c'\n\t\\"
console.log("quotes", JSON.stringify(rl.echo("a \"b\" 'c'\n\t\\")));
const long = "x".repeat(100000);
// CHECK: long 100000 true
console.log("long", rl.length_of(long), rl.echo(long) === long);
// CHECK: wrapped string 3
const wrapped = rl.String.from("abc");
console.log("wrapped string", rl.length_of(wrapped));
// CHECK: to string abc
console.log("to string", `${wrapped}`);
// CHECK: string type TypeError
try { rl.length_of(3); } catch (e) { console.log("string type", e.constructor.name); }

const inventory = new rl.Inventory();
inventory.owner = "alice";
// CHECK: owner alice 0
console.log("owner", inventory.owner, inventory.items.length);
rl.add_item(inventory, 1, "sword");
const first = inventory.items.at(0);
// CHECK: first 1 sword
console.log("first", first.id, first.name);
// the view survives the reallocations caused by appending
for (let i = 2; i <= 100; i++) {
  rl.add_item(inventory, i, `item ${i}`);
}
// CHECK: after growth 1 sword 100
console.log("after growth", first.id, first.name, rl.count(inventory));
first.name = "axe";
// CHECK: renamed axe
console.log("renamed", inventory.items.at(0).name);
// CHECK: last 100 item 100
const last = inventory.items.at(99);
console.log("last", last.id, last.name);
// CHECK: iterate 5050
let ids = 0;
for (const item of inventory.items) ids += item.id;
console.log("iterate", ids);
// CHECK: vector range RangeError
try { inventory.items.at(100); } catch (e) { console.log("vector range", e.constructor.name); }
// CHECK: negative index RangeError
try { inventory.items.at(-1); } catch (e) { console.log("negative index", e.constructor.name); }

// a view of an element that no longer exists throws
const popped = inventory.items.pop();
// CHECK: popped 100 item 100 true
console.log("popped", popped.id, popped.name, popped.owned);
// CHECK: removed element RangeError
try { last.id; } catch (e) { console.log("removed element", e.constructor.name); }
inventory.items.erase(0);
// CHECK: erased 2 98
console.log("erased", inventory.items.at(0).id, inventory.items.length);
inventory.items.clear();
// CHECK: cleared 0 true
console.log("cleared", inventory.items.length, inventory.items.empty());

const numbers = rl.range(10);
// CHECK: range 10 45 9
console.log("range", numbers.length, rl.sum(numbers), numbers.toArray()[9]);
numbers.assign(rl.range(3));
// CHECK: shrunk 3 0,1,2
console.log("shrunk", numbers.length, numbers.toArray().join(","));
// CHECK: vector methods 3 true
console.log("vector methods", numbers.size(), numbers.get(2) === 2);
numbers.append(7);
// CHECK: appended 10
console.log("appended", rl.sum(numbers));

// vectors from JavaScript arrays
// CHECK: from array 6
console.log("from array", rl.sum([1, 2, 3]));
// CHECK: empty array 0
console.log("empty array", rl.sum([]));
inventory.numbers = [4, 5];
// CHECK: field array 4,5
console.log("field array", inventory.numbers.toArray().join(","));
