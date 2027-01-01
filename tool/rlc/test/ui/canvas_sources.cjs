// The innermost widget under the mouse says where its rules are.
const assert = require("node:assert");
const { pathToFileURL } = require("node:url");
const { resolve } = require("node:path");

import(pathToFileURL(resolve(process.argv[2]))).then((base) => {
  const g = new Proxy({}, { get: (_, name) => (name === "measureText" ? () => ({ width: 50 }) : () => {}), set: () => true });
  const canvas = { width: 300, height: 300, getContext: () => g };
  const pictures = { font: () => null, sizes: new Map() };
  class Mark extends base.Square {}
  const Outer = base.located(Mark, "Game.slots[i0]", "a.rl:1:2", [3, "a.rl:5:1"]);
  const Inner = base.located(Mark, "Game.slots[i0].mark", "a.rl:2:2");
  const Button = base.locatedButton(Mark, "ActionButtons", "GamePass", "a.rl:3:1");
  assert.equal(Outer.name, "Mark");
  assert.notDeepEqual(Outer.source, Inner.source);

  const at = (Class, x, w) => Object.assign(new Class([4]), { rect: { x, y: 0, w, h: 50 } });
  const ctx = new base.Context(base.defaultTheme, canvas, null, null, pictures);
  const widgets = [at(Outer, 0, 100), at(Inner, 0, 50), at(Button, 200, 50), at(Mark, 0, 100)];
  // nobody asked, so nothing is kept
  for (const widget of widgets) base.drawChild(widget, 0, ctx);
  assert.equal(base.sourceAt(ctx, [10, 10]), null);
  ctx.sources = [];
  for (const widget of widgets) base.drawChild(widget, 0, ctx);
  const found = (x, event) => {
    const { location, path, list } = base.sourceAt(ctx, [x, 10], event) ?? {};
    return [location, path, list];
  };
  assert.deepEqual(found(10), ["a.rl:2:2", "Game.slots[4].mark", null]);
  assert.deepEqual(found(70), ["a.rl:1:2", "Game.slots[4]", null]);
  // the event of the widget around one without events
  assert.deepEqual(found(10, true), ["a.rl:5:1", "Game.slots[4]", null]);
  assert.deepEqual(found(210, true), ["a.rl:3:1", "GamePass", "ActionButtons"]);
  assert.equal(base.sourceAt(ctx, [150, 10]), null);
}).catch((error) => {
  console.error(error);
  process.exit(1);
});
