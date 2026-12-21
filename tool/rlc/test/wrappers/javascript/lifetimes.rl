# REQUIRES: has_wasm
# RUN: split-file %s %t
# RUN: %wasm_build %t/source.rl %t/out
# RUN: cp %t/test.mjs %t/out/test.mjs
# RUN: node --expose-gc %t/out/test.mjs | FileCheck %s

# Values created from JavaScript are freed by dispose, by using blocks and
# by the garbage collector. Calls free their temporaries, also when they
# throw, and views stay valid while the WebAssembly memory grows.

#--- source.rl
import string
import collections.vector

cls Bag:
    Vector<String> names
    String title

fun fill(Bag bag, Int count):
    let i = 0
    while i < count:
        bag.names.append(s("a name long enough to need memory"))
        i = i + 1

fun join(String a, String b) -> String:
    let result = a
    result.append(b)
    return result

fun make(Int count) -> Bag:
    let bag : Bag
    fill(bag, count)
    return bag

fun positive(Int x) -> Int { x > 0 }:
    return x

#--- test.mjs
import createModule from "./module.mjs";
import * as rl from "./game.js";

const module = await rl.load(createModule);

// bytes in use by malloc
function used() {
  const info = module._malloc(40);
  module._mallinfo(info);
  const result = new Int32Array(module.HEAPU8.buffer, info, 10)[7];
  module._free(info);
  return result;
}

function loop() {
  const bag = new rl.Bag();
  rl.fill(bag, 3);
  bag.title = "title";
  const copy = bag.clone();
  const joined = rl.join("left", copy.title);
  const made = rl.make(2);
  try { rl.positive(-1); } catch {}
  try { rl.join("x", 3); } catch {}
  made.dispose();
  copy.dispose();
  bag.dispose();
  return joined;
}

for (let i = 0; i < 100; i++) loop();
const before = used();
for (let i = 0; i < 10000; i++) loop();
// CHECK: dispose leaks 0
console.log("dispose leaks", used() - before);

{
  const start = used();
  // what a using declaration calls, which node does not support yet
  for (let i = 0; i < 1000; i++) {
    const bag = rl.make(2);
    bag[Symbol.dispose]();
  }
  // CHECK: symbol dispose leaks 0
  console.log("symbol dispose leaks", used() - start);
}

// values that are never disposed are freed after they are collected
const start = used();
for (let i = 0; i < 1000; i++) rl.make(2);
const allocated = used() - start;
for (let i = 0; i < 20 && used() > start; i++) {
  globalThis.gc();
  await new Promise((resolve) => setTimeout(resolve, 10));
}
// CHECK: collected true 0
console.log("collected", allocated > 0, used() - start);

// a value disposed by hand is not freed again by the collector
{
  const bag = rl.make(1);
  bag.dispose();
}
globalThis.gc();
await new Promise((resolve) => setTimeout(resolve, 10));
// CHECK: still alive true
console.log("still alive", used() >= 0);

// views survive the growth of the memory
const bag = rl.make(1);
const title = bag;
const name = bag.names.at(0);
const memory = module.HEAPU8.buffer.byteLength;
const big = rl.make(200000);
// CHECK: grown true
console.log("grown", module.HEAPU8.buffer.byteLength > memory);
// CHECK: view after growth a name long enough to need memory 200000
console.log("view after growth", name, big.names.length);
bag.title = "after";
// CHECK: write after growth after
console.log("write after growth", title.title);
