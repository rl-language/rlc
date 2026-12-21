// The base classes of the widgets that stdlib/ui/javascript_classes.rl
// writes, drawn on an HTML canvas.
//
// The generated module declares one class for each distinct widget of the
// scene of a game, with static fields that say what it shows: its children
// and the fields each child receives, the text of a label, the faces of a
// cell, and which action a click builds. This module only provides what does
// not depend on the game: building the children, the geometry of the
// layouts, drawing, and delivering clicks. It mirrors
// python/rlc/pygame_ui/base.py.
//
// Every widget is built with indices, the positions of the elements of the
// enclosing collections, outermost first. A widget measures the value its
// parent gives it, is placed in a rectangle and draws the value.

export const defaultTheme = {
  font_size: 28,
  text: "rgb(20, 20, 20)",
  background: "rgb(250, 250, 250)",
  cell: "rgb(220, 220, 220)",
  cell_size: 64,
  gap: 6,
  padding: 8,
  active: "rgb(0, 125, 96)",
  secondary: "rgb(102, 55, 180)",
  hover: "rgb(0, 156, 234)",
};

// The theme of a frame, the canvas it draws on, and the clickable widgets
// drawn in it.
export class Context {
  constructor(theme, canvas, state = null) {
    this.theme = theme;
    this.canvas = canvas;
    this.g = canvas.getContext("2d");
    this.state = state;
    this.targets = [];
    this.styles = new Map();
  }

  // A context with other sizes, sharing the targets and the state.
  restyled(sizes) {
    const key = JSON.stringify(sizes);
    if (!this.styles.has(key)) this.styles.set(key, new Context({ ...this.theme, ...sizes }, this.canvas));
    const styled = this.styles.get(key);
    styled.state = this.state;
    styled.targets = this.targets;
    return styled;
  }

  // pygame's default font at size n is about 0.7 n pixels high
  get font() {
    return `${Math.round(this.theme.font_size * 0.7)}px sans-serif`;
  }

  textSize(text) {
    this.g.font = this.font;
    return [Math.ceil(this.g.measureText(text).width), Math.round(this.theme.font_size * 0.7)];
  }

  write(text, x, y, align) {
    this.g.font = this.font;
    this.g.fillStyle = this.theme.text;
    this.g.textAlign = align;
    this.g.textBaseline = "middle";
    this.g.fillText(text, x, y);
  }
}

// ---- reading values of the game

// The text of a value of the game. Values of the program print themselves
// with the to_string of the program.
export function as_text(value) {
  return `${value}`;
}

// A number of the game, reading bounded ints and enums by their value.
export function as_number(value) {
  if (typeof value === "bigint") return Number(value);
  if (typeof value === "object" && value !== null && "value" in value) return as_number(value.value);
  return Number(value);
}

// The elements of an array or a vector of the game, or of a bounded
// vector, which has size and get methods.
export function items(collection) {
  if (typeof collection.toArray === "function") return collection.toArray();
  if (typeof collection.size === "function" && typeof collection.get === "function") {
    const found = [];
    for (let i = 0; i < collection.size(); i++) found.push(collection.get(i));
    return found;
  }
  return Array.from(collection);
}

// Reads the fields access names, as "turn_count.value", from a value.
export function reader(access) {
  if (!access) return (value) => value;
  const fields = access.split(".");
  return (value) => fields.reduce((part, field) => part[field], value);
}

// A call of the function name of the game, or null when its precondition,
// if it has one, does not hold.
export function callback(state, name, ...args) {
  const precondition = state.rl["can_" + name];
  if (precondition !== undefined && !precondition(state.game, ...args)) return null;
  return () => state.rl[name](state.game, ...args);
}

// ---- widgets

// A widget. A clickable one lists its mouse buttons in the static field
// buttons and builds what a click does in action.
export class Node {
  static buttons = [];

  constructor(indices) {
    this.indices = indices;
    this.rect = { x: 0, y: 0, w: 0, h: 0 };
  }

  get buttons() {
    return this.constructor.buttons;
  }

  measure(value, ctx) {
    return [0, 0];
  }

  place(rect) {
    this.rect = rect;
  }

  draw(value, ctx) {}

  // An action to apply, a function to call, or null.
  action(state, button) {
    return null;
  }
}

// Text: the value, or what the subclass computes from it in text.
export class Label extends Node {
  text(value) {
    return as_text(value);
  }

  measure(value, ctx) {
    return ctx.textSize(this.text(value));
  }

  draw(value, ctx) {
    ctx.write(this.text(value), this.rect.x, this.rect.y + this.rect.h / 2, "left");
  }
}

// A fixed text.
export class Caption extends Label {
  constructor(title) {
    super([]);
    this.title = title;
  }

  text(value) {
    return this.title;
  }
}

// The name of the member of an enum, from the static field names.
export class EnumLabel extends Label {
  static names = [];

  text(value) {
    return this.constructor.names[as_number(value)];
  }
}

function roundedRect(g, rect, radius) {
  g.beginPath();
  g.roundRect(rect.x, rect.y, rect.w, rect.h, radius);
}

// A square showing the [text, color] pair of faces at the value minus
// first, where color is a CSS color or null for the theme.
export class Cell extends Node {
  static faces = [];
  static first = 0;

  face(value) {
    return this.constructor.faces[as_number(value) - this.constructor.first];
  }

  measure(value, ctx) {
    return [ctx.theme.cell_size, ctx.theme.cell_size];
  }

  draw(value, ctx) {
    const [text, color] = this.face(value);
    const { x, y, w, h } = this.rect;
    ctx.g.fillStyle = color ?? ctx.theme.cell;
    ctx.g.fillRect(x, y, w, h);
    ctx.write(text, x + w / 2, y + h / 2, "center");
  }
}

// The text title in a padded rectangle.
export class Button extends Node {
  static title = "";

  measure(value, ctx) {
    return ctx.textSize(this.constructor.title).map((n) => n + 2 * ctx.theme.padding);
  }

  draw(value, ctx) {
    const { x, y, w, h } = this.rect;
    ctx.g.fillStyle = ctx.theme.cell;
    roundedRect(ctx.g, this.rect, 4);
    ctx.g.fill();
    ctx.write(this.constructor.title, x + w / 2, y + h / 2, "center");
  }
}

// ---- layouts: a layout shows [child, value of the child] pairs that parts
// returns, and decides where each child goes

export class Layout extends Node {
  measure(value, ctx) {
    this.gap = ctx.theme.gap;
    this.shown = this.parts(value);
    this.sizes = this.shown.map(([child, part]) => child.measure(part, ctx));
    return this.arrange();
  }

  draw(value, ctx) {
    for (const [child, part] of this.shown) drawChild(child, part, ctx);
  }
}

// The children the subclass lists in the static field children as
// [attribute, class, fields] triples, each showing the fields of the value.
export class Container extends Layout {
  static children = [];

  constructor(indices, children = null) {
    super(indices);
    this.nodes = [];
    for (const [attribute, make, access] of children ?? this.constructor.children) {
      const node = new make(indices);
      this[attribute] = node;
      this.nodes.push([node, reader(access)]);
    }
  }

  parts(value) {
    return this.nodes.map(([node, read]) => [node, read(value)]);
  }
}

export class Column extends Container {
  static axis = 1;

  arrange() {
    const a = this.constructor.axis;
    const main = this.sizes.reduce((sum, size) => sum + size[a], 0) + this.gap * Math.max(0, this.sizes.length - 1);
    const cross = Math.max(0, ...this.sizes.map((size) => size[1 - a]));
    return a === 0 ? [main, cross] : [cross, main];
  }

  place(rect) {
    super.place(rect);
    const a = this.constructor.axis;
    const position = [rect.x, rect.y];
    this.shown.forEach(([child], i) => {
      const [w, h] = this.sizes[i];
      child.place({ x: position[0], y: position[1], w, h });
      position[a] += this.sizes[i][a] + this.gap;
    });
  }
}

export class Row extends Column {
  static axis = 0;
}

class Fixed extends Caption {
  constructor(indices, title) {
    super(title);
  }
}

// The fixed text title before child, a [class, fields] pair.
export class Titled extends Row {
  static title = "";
  static child = null;

  constructor(indices) {
    const [make, access] = new.target.child;
    const title = new.target.title;
    super(indices, [["caption", class extends Fixed { constructor(i) { super(i, title); } }, ""], ["content", make, access]]);
  }
}

// Children over each other from the top left corner, the first at the
// bottom.
export class Layers extends Container {
  arrange() {
    return [0, 1].map((a) => Math.max(0, ...this.sizes.map((size) => size[a])));
  }

  place(rect) {
    super.place(rect);
    this.shown.forEach(([child], i) => {
      const [w, h] = this.sizes[i];
      child.place({ x: rect.x, y: rect.y, w, h });
    });
  }
}

// The children drawn with the sizes of the theme in the static field style
// replaced.
export class Styled extends Layers {
  static style = {};

  measure(value, ctx) {
    return super.measure(value, ctx.restyled(this.constructor.style));
  }

  draw(value, ctx) {
    super.draw(value, ctx.restyled(this.constructor.style));
  }
}

// The whole game: the static field child is a [class, fields] pair.
export class Root extends Layers {
  static child = null;

  constructor() {
    super([], [["game", ...new.target.child]]);
  }
}

// The count elements of an array in rows of columns, each shown by item, a
// [class, fields] pair, and as large as the largest.
export class Grid extends Layout {
  static columns = 1;
  static count = 0;
  static item = null;

  constructor(indices) {
    super(indices);
    const [make, access] = this.constructor.item;
    this.items = Array.from({ length: this.constructor.count }, (_, i) => new make([...indices, i]));
    this.read = reader(access);
  }

  parts(value) {
    return this.items.map((node, i) => [node, this.read(value.at(i))]);
  }

  arrange() {
    this.cell = [0, 1].map((a) => Math.max(0, ...this.sizes.map((size) => size[a])));
    const columns = this.constructor.columns;
    const rows = Math.ceil(this.sizes.length / columns);
    return [columns, rows].map((n, a) => Math.max(0, n * this.cell[a] + this.gap * (n - 1)));
  }

  place(rect) {
    super.place(rect);
    const [w, h] = this.cell;
    const columns = this.constructor.columns;
    this.shown.forEach(([child], i) => {
      const row = Math.floor(i / columns);
      const column = i % columns;
      child.place({ x: rect.x + column * (w + this.gap), y: rect.y + row * (h + this.gap), w, h });
    });
  }
}

// The elements of a vector or an array, each shown by item, a
// [class, fields] pair, created as the collection grows.
function elements(base) {
  return class extends base {
    static item = null;

    constructor(indices) {
      super(indices, []);
      this.items = [];
      this.read = reader(this.constructor.item[1]);
    }

    parts(value) {
      const found = items(value);
      while (this.items.length < found.length) {
        this.items.push(new this.constructor.item[0]([...this.indices, this.items.length]));
      }
      return found.map((element, i) => [this.items[i], this.read(element)]);
    }
  };
}

// The elements one under the other.
export class List extends elements(Column) {}

// The elements on the squares of a grid of cells of the theme, at the column
// and row their fields x and y hold. It takes no space, so that in Layers
// the elements appear over a grid.
export class Scatter extends elements(Layout) {
  static x = "";
  static y = "";

  measure(value, ctx) {
    super.measure(value, ctx);
    this.pitch = ctx.theme.cell_size + ctx.theme.gap;
    this.side = ctx.theme.cell_size;
    const { x, y } = this.constructor;
    this.at = items(value).map((e) => [as_number(e[x]), as_number(e[y])]);
    return [0, 0];
  }

  arrange() {
    return [0, 0];
  }

  place(rect) {
    super.place(rect);
    this.shown.forEach(([child], i) => {
      const [column, row] = this.at[i];
      child.place({ x: rect.x + column * this.pitch, y: rect.y + row * this.pitch, w: this.side, h: this.side });
    });
  }
}

// ---- clicks

// Draws child, then marks it if a click on it is legal now.
export function drawChild(child, value, ctx) {
  child.draw(value, ctx);
  if (child.buttons.length === 0) return;
  ctx.targets.push(child);
  if (ctx.state === null) return;
  const enabled = child.buttons.filter((b) => prepare(ctx.state, child, b) !== null);
  const g = ctx.g;
  const r = child.rect;
  if (enabled.length === 0 && child instanceof Button) {
    g.globalAlpha = 165 / 255;
    g.fillStyle = ctx.theme.background;
    g.fillRect(r.x, r.y, r.w, r.h);
    g.globalAlpha = 1;
  }
  g.lineWidth = 2;
  if (enabled.includes(1)) {
    g.strokeStyle = ctx.theme.active;
    roundedRect(g, { x: r.x + 1, y: r.y + 1, w: r.w - 2, h: r.h - 2 }, 3);
    g.stroke();
  }
  if (enabled.includes(3)) {
    // Keep the second cue visible when both buttons are legal.
    g.strokeStyle = ctx.theme.secondary;
    roundedRect(g, { x: r.x + 3, y: r.y + 3, w: r.w - 6, h: r.h - 6 }, 2);
    g.stroke();
  }
}

// What clicking node with button would do now, or null when it is not legal.
export function prepare(state, node, button) {
  if (state.is_done()) return null;
  const effect = node.action(state, button);
  if (effect === null || typeof effect === "function") return effect;
  return state.can_apply(effect) ? effect : null;
}

function inside(rect, [x, y]) {
  return x >= rect.x && y >= rect.y && x < rect.x + rect.w && y < rect.y + rect.h;
}

// The topmost widget at position where a click with button is legal now,
// with what the click would do, so that a unit standing on a square does not
// hide the moves of the square.
export function hit(ctx, position, button, state) {
  for (let i = ctx.targets.length - 1; i >= 0; i--) {
    const node = ctx.targets[i];
    if (!inside(node.rect, position) || !node.buttons.includes(button)) continue;
    const effect = prepare(state, node, button);
    if (effect !== null) return [node, effect];
  }
  return [null, null];
}

// Applies a click on the widgets of the last frame. Returns whether
// something happened.
export function dispatch(ctx, state, position, button) {
  const [, effect] = hit(ctx, position, button, state);
  if (effect === null) return false;
  if (typeof effect === "function") effect();
  else state.step(effect);
  return true;
}

// ---- frames

// What the widgets need of a game: the generated wrapper, the game, and
// applying actions to it.
export function gameState(rl, game) {
  return {
    rl,
    game,
    is_done: () => game.is_done(),
    can_apply: (action) => rl.can_apply(action, game),
    step: (action) => rl.apply(action, game),
  };
}

export function canvasSize(root, value, ctx) {
  const pad = ctx.theme.padding;
  const [w, h] = root.measure(value, ctx);
  return [Math.max(1, w + 2 * pad), Math.max(1, h + 2 * pad)];
}

// Lays root out for value inside the padding of the canvas and draws it.
export function draw(root, value, ctx, state = null) {
  const pad = ctx.theme.padding;
  const [w, h] = root.measure(value, ctx);
  root.place({ x: pad, y: pad, w, h });
  ctx.state = state;
  ctx.targets.length = 0;
  ctx.g.fillStyle = ctx.theme.background;
  ctx.g.fillRect(0, 0, ctx.canvas.width, ctx.canvas.height);
  root.draw(value, ctx);
}

function hover(root, ctx, position) {
  for (const button of [1, 3]) {
    const [node] = hit(ctx, position, button, ctx.state);
    if (node !== null) {
      ctx.g.strokeStyle = ctx.theme.hover;
      ctx.g.lineWidth = 3;
      roundedRect(ctx.g, node.rect, 3);
      ctx.g.stroke();
      return;
    }
  }
}

// Shows the game of state on canvas and applies the clicks on it. Returns
// the context, whose redraw method draws the game again after it changed
// from outside.
export function run(build, state, canvas, theme = {}) {
  const root = new build();
  const ctx = new Context({ ...defaultTheme, ...theme }, canvas);
  let pointer = null;
  ctx.redraw = () => {
    const [w, h] = canvasSize(root, state.game, ctx);
    if (canvas.width !== w || canvas.height !== h) {
      canvas.width = w;
      canvas.height = h;
    }
    draw(root, state.game, ctx, state);
    if (pointer) hover(root, ctx, pointer);
  };
  const position = (event) => {
    const box = canvas.getBoundingClientRect();
    return [event.clientX - box.left, event.clientY - box.top];
  };
  canvas.addEventListener("contextmenu", (event) => event.preventDefault());
  canvas.addEventListener("mousedown", (event) => {
    const button = { 0: 1, 2: 3 }[event.button];
    if (button !== undefined && dispatch(ctx, state, position(event), button)) ctx.redraw();
  });
  canvas.addEventListener("mousemove", (event) => {
    pointer = position(event);
    ctx.redraw();
  });
  canvas.addEventListener("mouseleave", () => {
    pointer = null;
    ctx.redraw();
  });
  ctx.redraw();
  return ctx;
}
