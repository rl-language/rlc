// The base classes of the widgets that stdlib/ui/interface.rl
// writes, drawn on an HTML canvas.
//
// The generated module declares one class for each distinct widget of the
// scene of a game, with static fields that say what it shows: its children
// and the fields each child receives, the text of a label, the color of a
// square, and which action a click builds. This module only provides what does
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
  square_size: 64,
  gap: 6,
  padding: 8,
  active: "rgb(0, 125, 96)",
  secondary: "rgb(102, 55, 180)",
  hover: "rgb(0, 156, 234)",
  selected: "rgb(235, 140, 20)",
  // the color that the Tinted around a widget gives
  tint: null,
  // the background of buttons, null for that of the cells, the color at its
  // bottom, null for the same, how round they are and how far their shadow goes
  button: null,
  button_fade: null,
  button_radius: 4,
  button_shadow: 0,
  // a font file, or names of fonts as in CSS
  font_name: "",
  bold: false,
};

// The pictures of a game, loaded once from the URL assets. Since a browser
// loads them while the game is shown, changed is called after each.
export class Pictures {
  constructor(assets = ".") {
    this.assets = assets;
    this.loaded = new Map();
    this.changed = () => {};
    // the sizes of the texts, by their font and text. A page can load a font
    // of its own later, and then they are measured again
    this.sizes = new Map();
    globalThis.document?.fonts?.addEventListener?.("loadingdone", () => this.sizes.clear());
  }

  // The picture in file, and whether it is ready, loading or missing.
  get(file) {
    if (!this.loaded.has(file)) {
      const entry = { image: new Image(), status: "loading" };
      this.loaded.set(file, entry);
      const settle = (status) => () => {
        entry.status = status;
        this.changed();
      };
      entry.image.onload = settle("ready");
      entry.image.onerror = settle("missing");
      entry.image.src = `${this.assets}/${file.split("/").map(encodeURIComponent).join("/")}`;
    }
    return this.loaded.get(file);
  }

  // The CSS name of a font: face itself, or that of the file face when it
  // has a dot, which is null until the file is loaded.
  font(face) {
    if (!face.includes(".")) return face || null;
    if (!this.loaded.has(face)) {
      const entry = { status: "loading", name: `rlc font ${this.loaded.size}` };
      this.loaded.set(face, entry);
      const url = `${this.assets}/${face.split("/").map(encodeURIComponent).join("/")}`;
      const font = new FontFace(entry.name, `url("${url}")`);
      const settle = (status) => () => {
        entry.status = status;
        this.changed();
      };
      font.load().then(() => document.fonts.add(font)).then(settle("ready"), settle("missing"));
    }
    const { status, name } = this.loaded.get(face);
    return status === "ready" ? `"${name}"` : null;
  }
}

// What a color is when it is that of the Tinted around the widget.
const TINT = "tint";

// The theme of a frame, the canvas it draws on, and the clickable widgets
// drawn in it. viewer is the player who looks at the game, who does not see
// what only other players know. It is null for someone who only sees what
// everyone knows, and "all" for someone who sees everything.
export class Context {
  constructor(theme, canvas, state = null, viewer = null, pictures = null) {
    this.theme = theme;
    this.canvas = canvas;
    this.g = canvas.getContext("2d");
    this.state = state;
    this.viewer = viewer;
    this.pictures = pictures ?? new Pictures();
    this.targets = [];
    // the widgets of the frame that know their rules, the topmost last, or null
    // when nobody asks for them: see sourceAt
    this.sources = null;
    // the Tooltips of the frame, with the value and the context of each
    this.tooltips = new Map();
    // the WithTooltips of the frame, the topmost last, with the value and the
    // context of what each shows beside the mouse
    this.hints = [];
    // where the one under the mouse is
    this.over = "";
    // the Viewports of the frame, the topmost last
    this.views = [];
    // the InputBlockings of the frame, the topmost last
    this.blockers = [];
    // the Frame of the Scaled or the Viewport that is being drawn
    this.frame = null;
    // what the mouse is over, as [name, value] of its OnHover, and since when
    this.pointed = null;
    this.since = 0;
    this.tooltipDelay = 300;
    // the Animations of the frame
    this.animations = [];
    // How far the animation that is being measured is: the milliseconds since
    // it started or since its Delayed ended, the progress from 0 to 1000 of
    // the Lasts around what is measured, and whether something in it is still
    // to be shown.
    // With moving false, a Glides shows its elements where they are now.
    this.clock = { elapsed: 0, progress: 0, running: false, moving: true, now: () => performance.now() };
    // whether what can be clicked now is marked
    this.marks = true;
    this.styles = new Map();
  }

  // Says to the state who looks, for the functions of the game that take the
  // viewer: a player, -1 for nobody, or -2 for "all".
  look(state) {
    this.state = state;
    if (state !== null) state.viewer = { null: -1, all: -2 }[this.viewer] ?? this.viewer;
  }

  // A context with other sizes, sharing the targets and the state.
  restyled(given) {
    const sizes = Object.fromEntries(Object.entries(given).map(([name, value]) =>
      [name, value === TINT ? this.theme.tint ?? this.theme[name] : value]));
    const key = JSON.stringify(sizes);
    if (!this.styles.has(key)) this.styles.set(key, new Context({ ...this.theme, ...sizes }, this.canvas, null, null, this.pictures));
    const styled = this.styles.get(key);
    styled.state = this.state;
    styled.viewer = this.viewer;
    styled.targets = this.targets;
    styled.sources = this.sources;
    styled.tooltips = this.tooltips;
    styled.hints = this.hints;
    styled.views = this.views;
    styled.blockers = this.blockers;
    styled.frame = this.frame;
    styled.marks = this.marks;
    styled.animations = this.animations;
    styled.clock = this.clock;
    return styled;
  }

  // pygame's default font at size n is about 0.7 n pixels high
  get font() {
    const face = this.pictures.font(this.theme.font_name);
    const size = Math.round(this.theme.font_size * 0.7);
    return `${this.theme.bold ? "bold " : ""}${size}px ${face ? `${face}, ` : ""}sans-serif`;
  }

  // The color of a widget, or usual when it has none.
  paint(color, usual = null) {
    return (color === TINT ? this.theme.tint : color) ?? usual;
  }

  // Most texts are the same in the next frame, so each is measured once.
  textSize(text) {
    const { sizes } = this.pictures;
    const { font } = this;
    const key = `${font}\n${text}`;
    let width = sizes.get(key);
    if (width === undefined) {
      this.g.font = font;
      width = Math.ceil(this.g.measureText(text).width);
      if (sizes.size >= 4096) sizes.clear();
      sizes.set(key, width);
    }
    return [width, Math.round(this.theme.font_size * 0.7)];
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

// What a value of several types, such as Unit | Door, holds now.
export function current_value(value) {
  return value.as(value.kind);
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
  if (typeof collection._data?.get === "function") return items(collection._data);
  return Array.from(collection);
}

// The field name of value. The wrapper adds an underscore to the name of a
// field that is also that of a method of its class.
function field(value, name) {
  const found = value[name];
  return typeof found === "function" && `${name}_` in value ? value[`${name}_`] : found;
}

// Reads the fields access names, as "turn_count.value", from a value.
export function reader(access) {
  if (!access) return (value) => value;
  const fields = access.split(".");
  return (value) => fields.reduce(field, value);
}

// The value selected under name by a Select click, or null.
export function selected(state, name) {
  return state.selection[name] ?? null;
}

// A click that selects value under name, or clears the selection when value
// is selected already.
export function select(state, name, value) {
  return () => {
    if (state.selection[name] === value) delete state.selection[name];
    else state.selection[name] = value;
  };
}

// The mouse over a widget that selects value under name.
export function look(state, name, value) {
  const effect = () => { state.selection[name] = value; };
  effect.pointed = [name, value];
  return effect;
}

// What changes whenever the legal clicks can change.
function moment(state) {
  return JSON.stringify([state.version, state.busy, state.viewer, state.selection]);
}

// Whether the precondition of the function name, if it has one, holds.
function allowed(rl, name, args) {
  const precondition = rl["can_" + name];
  return precondition === undefined || precondition(...args);
}

// The function name of the game. The wrapper adds an underscore to a name that
// is a word of JavaScript, and to load, which is a function of its own.
function exported(rl, name) {
  return name !== "load" && name in rl ? rl[name] : rl[`${name}_`];
}

// What the function name of the game returns for args, or null when its
// precondition does not hold.
export function ask(state, name, ...args) {
  if (Array.isArray(name)) {
    const [method, guard] = name;
    const [receiver, ...rest] = args;
    if (receiver[guard] !== undefined && !receiver[guard](...rest)) return null;
    return receiver[method](...rest);
  }
  return allowed(state.rl, name, args) ? exported(state.rl, name)(...args) : null;
}

// What the function name of the game returns, or null when one of args is
// null or the precondition of the function does not hold.
export function resultOf(state, name, ...args) {
  return args.includes(null) ? null : ask(state, name, state.game, ...args);
}

// The same for a function that returns a number.
export function call(state, name, ...args) {
  const result = resultOf(state, name, ...args);
  return result === null ? null : as_number(result);
}

// The pixel in the fields x and y of what the function name of the game
// returns, or two null when there is none, as in call.
export function pixel(state, name, ...args) {
  const position = resultOf(state, name, ...args);
  if (position === null) return [null, null];
  const { x, y } = position;
  return [as_number(x), as_number(y)];
}

// ---- widgets

// A widget. A clickable one lists its mouse buttons in the static field
// buttons and builds what a click does in action.
export class Node {
  static buttons = [];
  // whether a legal click is marked, and an illegal one drawn in a shade
  static marked = true;
  static shaded = false;
  // how round what it draws is, for its marks, or null for the usual ones
  corner = null;
  // the Frame it was drawn in, or null when it is as large as it says, and
  // its rect is in pixels of the canvas
  frame = null;
  // how many InputBlockings were drawn before it was finished: those after
  // them are in front of it
  after = 0;

  constructor(indices) {
    this.indices = indices;
    this.rect = { x: 0, y: 0, w: 0, h: 0 };
  }

  get buttons() {
    return this.constructor.buttons;
  }

  // The size of the widget, or null when there is nothing to show.
  measure(value, ctx) {
    return [0, 0];
  }

  place(rect) {
    this.rect = rect;
  }

  draw(value, ctx) {}

  // Marks the widget with a line, inset pixels inside its border.
  outline(ctx, color, width, inset = 0) {
    const { x, y, w, h } = this.rect;
    ctx.g.strokeStyle = color;
    ctx.g.lineWidth = width;
    const radius = this.corner === null ? 3 : Math.max(0, this.corner - inset);
    roundedRect(ctx.g, { x: x + inset, y: y + inset, w: w - 2 * inset, h: h - 2 * inset }, radius);
    ctx.g.stroke();
  }

  // An action to apply, a function to call, or null.
  action(state, button) {
    return null;
  }

  // The first of effects, which action can return, that is legal.
  first_legal(state, ...effects) {
    for (const effect of effects)
      if (effect !== null && (typeof effect === "function" || state.can_apply(effect))) return effect;
    return null;
  }

  // Whether a Select click on the widget chose what it shows.
  is_selected(state) {
    return false;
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

// Text that continues on another line after width pixels.
export class Paragraph extends Label {
  static width = 0;

  measure(value, ctx) {
    this.lines = [];
    for (const part of this.text(value).split("\n")) {
      let line = "";
      for (const word of part.split(/\s+/).filter(Boolean)) {
        const longer = line ? `${line} ${word}` : word;
        if (line && ctx.textSize(longer)[0] > this.constructor.width) {
          this.lines.push(line);
          line = word;
        } else line = longer;
      }
      this.lines.push(line);
    }
    this.step = Math.round(ctx.theme.font_size * 0.9);
    return [Math.max(...this.lines.map((line) => ctx.textSize(line)[0])), this.lines.length * this.step];
  }

  draw(value, ctx) {
    this.lines.forEach((line, i) => ctx.write(line, this.rect.x, this.rect.y + (i + 0.5) * this.step, "left"));
  }
}

// The fixed text title.
export class Caption extends Label {
  static title = "";

  text(value) {
    return this.constructor.title;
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

// Fills a rectangle with color at the top, and fade at the bottom when it is
// not null, over a shadow that reaches shadow pixels around it.
function fillBox(g, rect, radius, color, fade = null, shadow = 0) {
  g.save();
  if (shadow > 0) {
    // the pixels of a shadow are those of the screen
    const scale = g.getTransform().a;
    g.shadowColor = "rgba(0, 0, 0, 0.45)";
    g.shadowBlur = shadow * scale;
    g.shadowOffsetY = shadow * scale / 3;
  }
  g.fillStyle = color;
  if (fade !== null) {
    g.fillStyle = g.createLinearGradient(0, rect.y, 0, rect.y + rect.h);
    g.fillStyle.addColorStop(0, color);
    g.fillStyle.addColorStop(1, fade);
  }
  roundedRect(g, rect, radius);
  g.fill();
  g.restore();
}

// Fills the background of the button node.
function fillButton(node, ctx) {
  const { button, button_fade: fade, button_radius: radius, button_shadow: shadow, cell } = ctx.theme;
  node.corner = radius;
  fillBox(ctx.g, node.rect, radius, button ?? cell, fade, shadow);
}

// A square with text in the middle. color is null for that of the theme.
export class Square extends Node {
  static text = "";
  static color = null;

  measure(value, ctx) {
    return [ctx.theme.square_size, ctx.theme.square_size];
  }

  draw(value, ctx) {
    const { text, color } = this.constructor;
    const { x, y, w, h } = this.rect;
    ctx.g.fillStyle = ctx.paint(color, ctx.theme.cell);
    ctx.g.fillRect(x, y, w, h);
    if (text) ctx.write(text, x + w / 2, y + h / 2, "center");
  }
}

// A value that is not shown.
export class Unseen extends Node {
  measure(value, ctx) {
    return null;
  }
}

// A circle of radius pixels, drawn with a line width pixels wide, or filled
// when width is 0. color is null for that of the theme.
export class Ring extends Node {
  static radius = 0;
  static width = 0;
  static color = null;

  measure(value, ctx) {
    return [2 * this.constructor.radius, 2 * this.constructor.radius];
  }

  // A line width pixels wide whose outer border has the given radius.
  circle(g, radius, width) {
    circlePath(g, this.rect, radius, width);
  }

  draw(value, ctx) {
    const { radius, width, color } = this.constructor;
    drawCircle(ctx.g, this.rect, radius, width, ctx.paint(color, ctx.theme.active));
  }

  outline(ctx, color, width, inset = 0) {
    drawCircle(ctx.g, this.rect, this.constructor.radius - inset, width, color);
  }
}

// A circle at the center of rect, for a line width pixels wide whose outer
// border has the given radius.
function circlePath(g, { x, y, w, h }, radius, width) {
  g.beginPath();
  g.arc(x + w / 2, y + h / 2, Math.max(0, radius - width / 2), 0, 2 * Math.PI);
}

// That circle, filled when width is 0.
function drawCircle(g, rect, radius, width, color) {
  circlePath(g, rect, radius, width);
  if (width === 0) {
    g.fillStyle = color;
    g.fill();
  } else {
    g.strokeStyle = color;
    g.lineWidth = width;
    g.stroke();
  }
}

// A rectangle of size pixels filled with color, or with that of the cells of
// the theme when it is null.
export class Filled extends Node {
  static size = [0, 0];
  static color = null;
  static fade = null;
  static radius = 0;
  static shadow = 0;

  measure(value, ctx) {
    return this.constructor.size;
  }

  draw(value, ctx) {
    const { color, fade, radius, shadow } = this.constructor;
    this.corner = radius || null;
    fillBox(ctx.g, this.rect, radius, ctx.paint(color, ctx.theme.cell), ctx.paint(fade), shadow);
  }
}

// The picture in file scaled to size, or a box with its name when it is
// missing.
export class Picture extends Node {
  static file = "";
  static size = [0, 0];

  file_of(value) {
    return this.constructor.file;
  }

  measure(value, ctx) {
    return this.constructor.size;
  }

  draw(value, ctx) {
    const { x, y, w, h } = this.rect;
    const file = this.file_of(value);
    const { image, status } = ctx.pictures.get(file);
    const g = ctx.g;
    if (status === "ready") {
      g.drawImage(image, x, y, w, h);
      return;
    }
    g.fillStyle = ctx.theme.cell;
    g.fillRect(x, y, w, h);
    if (status === "loading") return;
    g.save();
    g.beginPath();
    g.rect(x, y, w, h);
    g.clip();
    g.strokeStyle = ctx.theme.text;
    g.lineWidth = 2;
    g.stroke();
    // a name that does not fit shows its beginning
    const width = ctx.textSize(file)[0];
    ctx.write(file, x + Math.max(2, (w - width) / 2), y + h / 2, "left");
    g.restore();
  }
}

// The picture whose name has the value in place of {} in file: the name in
// names for the member of an enum, otherwise its text.
export class PictureOf extends Picture {
  static names = null;

  file_of(value) {
    const { file, names } = this.constructor;
    if (names !== null) return file.replaceAll("{}", () => names[as_number(value)]);
    const bounded = typeof value === "object" && value !== null && "value" in value;
    return file.replaceAll("{}", () => as_text(bounded ? value.value : value));
  }
}

// The text title in a padded rectangle.
export class Button extends Node {
  static title = "";
  static shaded = true;

  measure(value, ctx) {
    return ctx.textSize(this.constructor.title).map((n) => n + 2 * ctx.theme.padding);
  }

  draw(value, ctx) {
    const { x, y, w, h } = this.rect;
    fillButton(this, ctx);
    ctx.write(this.constructor.title, x + w / 2, y + h / 2, "center");
  }
}

// ---- layouts: a layout shows [child, value of the child] pairs that parts
// returns, and decides where each child goes

//
// Children that measure null show nothing now, and are left out. A layout of
// such children shows nothing either, as does an empty one that hides.

export class Layout extends Node {
  static hides = false;

  measure(value, ctx) {
    this.gap = ctx.theme.gap;
    const parts = this.parts(value, ctx);
    const sizes = parts.map(([child, part]) => child.measure(part, ctx));
    // the positions in parts of the children that are shown
    this.kept = [...sizes.keys()].filter((i) => sizes[i] !== null);
    this.shown = this.kept.map((i) => parts[i]);
    this.sizes = this.kept.map((i) => sizes[i]);
    if (this.kept.length === 0 && (parts.length !== 0 || this.constructor.hides)) return null;
    return this.arrange();
  }

  draw(value, ctx) {
    for (const [child, part] of this.shown) drawChild(child, part, ctx);
  }
}

// The children the subclass lists in the static field children as
// [attribute, class, fields] triples, each showing the fields of the value.
// A child is also the attribute of that name, unless the widget uses the name
// itself, as for a field of the game called place.
export class Container extends Layout {
  static children = [];

  constructor(indices, children = null) {
    super(indices);
    this.nodes = [];
    for (const [attribute, make, access] of children ?? this.constructor.children) {
      const node = new make(indices);
      if (!(attribute in this)) this[attribute] = node;
      this.nodes.push([node, reader(access)]);
    }
  }

  parts(value, ctx) {
    return this.nodes.map(([node, read]) => [node, read(value)]);
  }
}

export class Column extends Container {
  static axis = 1;
  // whether the children go to the middle of the other axis
  static middle = false;

  arrange() {
    const a = this.constructor.axis;
    const main = this.sizes.reduce((sum, size) => sum + size[a], 0) + this.gap * Math.max(0, this.sizes.length - 1);
    const cross = Math.max(0, ...this.sizes.map((size) => size[1 - a]));
    return a === 0 ? [main, cross] : [cross, main];
  }

  place(rect) {
    super.place(rect);
    const { axis: a, middle } = this.constructor;
    const position = [rect.x, rect.y];
    const start = position[1 - a];
    const cross = Math.max(0, ...this.sizes.map((size) => size[1 - a]));
    this.shown.forEach(([child], i) => {
      const [w, h] = this.sizes[i];
      if (middle) position[1 - a] = start + Math.floor((cross - this.sizes[i][1 - a]) / 2);
      child.place({ x: position[0], y: position[1], w, h });
      position[a] += this.sizes[i][a] + this.gap;
    });
  }
}

export class Row extends Column {
  static axis = 0;
}

// The fixed text title before child, a [class, fields] pair.
export class Titled extends Row {
  static title = "";
  static child = null;

  constructor(indices) {
    const [make, access] = new.target.child;
    const title = new.target.title;
    super(indices, [["caption", class extends Caption { static title = title; }, ""], ["content", make, access]]);
  }
}

// Whether the children of node can continue on the next line of a Wrap:
// those of a list, and the buttons of a row of buttons.
function flows(node) {
  if (node.buttons.length !== 0) return false;
  if (node instanceof List) return true;
  return node instanceof Row && !(node instanceof Titled) && node.nodes.every(([child]) => child.buttons.length !== 0);
}

// Children side by side in lines of at most width pixels.
export class Wrap extends Container {
  static width = 0;
  static hides = true;

  parts(value, ctx) {
    return super.parts(value, ctx).flatMap(([node, part]) => (flows(node) ? node.parts(part, ctx) : [[node, part]]));
  }

  arrange() {
    this.at = [];
    let [x, y, height, widest] = [0, 0, 0, 0];
    for (const [w, h] of this.sizes) {
      if (x !== 0 && x + w > this.constructor.width) {
        x = 0;
        y += height + this.gap;
        height = 0;
      }
      this.at.push([x, y]);
      widest = Math.max(widest, x + w);
      height = Math.max(height, h);
      x += w + this.gap;
    }
    return [widest, y + height];
  }

  place(rect) {
    super.place(rect);
    this.shown.forEach(([child], i) => {
      const [x, y] = this.at[i];
      const [w, h] = this.sizes[i];
      child.place({ x: rect.x + x, y: rect.y + y, w, h });
    });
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

  // What shows a single child is marked as the child is.
  outline(ctx, color, width, inset = 0) {
    if (this.shown.length === 1) this.shown[0][0].outline(ctx, color, width, inset);
    else super.outline(ctx, color, width, inset);
  }
}

// The first child while the static field function of the game returns true
// for the value, or for the whole game, and otherwise the second, if there
// is one.
export class When extends Layers {
  static function = "";
  static whole_game = false;
  // whether the function takes the viewer too
  static asks_viewer = false;
  static hides = true;

  ask(value, ctx) {
    if (ctx.state === null) return null;
    const { function: name, whole_game, asks_viewer } = this.constructor;
    return ask(ctx.state, name, whole_game ? ctx.state.game : value, ...(asks_viewer ? [ctx.state.viewer] : []));
  }

  parts(value, ctx) {
    const chosen = this.ask(value, ctx) ? 0 : 1;
    return this.nodes.slice(chosen, chosen + 1).map(([node, read]) => [node, read(value)]);
  }
}

// The child at the position of the value, a number or the member of an enum. The
// first child is for the number first.
export class Switch extends Layers {
  static first = 0;
  static hides = true;

  parts(value, ctx) {
    const [node, read] = this.nodes[as_number(value) - this.constructor.first];
    return [[node, read(value)]];
  }
}

// The child for the type that a value of several types holds now.
export class CurrentValue extends Layers {
  static hides = true;

  parts(value, ctx) {
    const [node, read] = this.nodes[value._tag()];
    return [[node, read(current_value(value))]];
  }
}

// The child showing what the function of the game returns.
export class Computed extends When {
  parts(value, ctx) {
    const result = this.ask(value, ctx);
    return result === null ? [] : this.nodes.map(([node, read]) => [node, read(result)]);
  }
}

// The child showing the result of a function of the game for arguments that
// the subclass reads.
export class ComputedFor extends Layers {
  static hides = true;

  result(state) {
    return null;
  }

  parts(value, ctx) {
    const result = ctx.state === null ? null : this.result(ctx.state);
    return result === null ? [] : this.nodes.map(([node, read]) => [node, read(result)]);
  }
}

// A circle as a Ring, whose radius is what the function of the game returns,
// with the child at its center.
export class Disc extends When {
  static width = 0;
  static color = null;
  radius = 0;

  parts(value, ctx) {
    return this.nodes.map(([node, read]) => [node, read(value)]);
  }

  measure(value, ctx) {
    const radius = this.ask(value, ctx);
    if (radius === null) return null;
    this.radius = as_number(radius);
    // the disc is there also when the child shows nothing
    super.measure(value, ctx);
    return [2 * this.radius, 2 * this.radius];
  }

  place(rect) {
    super.place(rect);
    placeCentered(this, rect);
  }

  draw(value, ctx) {
    const { width, color } = this.constructor;
    drawCircle(ctx.g, this.rect, this.radius, width, ctx.paint(color, ctx.theme.active));
    super.draw(value, ctx);
  }

  outline(ctx, color, width, inset = 0) {
    drawCircle(ctx.g, this.rect, this.radius - inset, width, color);
  }
}

// The children with the color that the function of the game returns, an Rgb or
// a member of the enum Palette, whose names are in the static field names.
export class Tinted extends When {
  static names = null;
  tint = null;

  parts(value, ctx) {
    return this.nodes.map(([node, read]) => [node, read(value)]);
  }

  measure(value, ctx) {
    const color = this.ask(value, ctx);
    if (color === null) return null;
    const { names } = this.constructor;
    const name = names?.[as_number(color)];
    if (names === null) {
      const numbers = [color.r, color.g, color.b].map(as_number).join(", ");
      const opaque = 100 - as_number(color.transparency);
      this.tint = opaque === 100 ? `rgb(${numbers})` : `rgba(${numbers}, ${opaque}%)`;
    }
    else this.tint = name === "none" || name === TINT ? null : name;
    return super.measure(value, ctx.restyled({ tint: this.tint }));
  }

  draw(value, ctx) {
    super.draw(value, ctx.restyled({ tint: this.tint }));
  }
}

// The shape whose corners the function of the game returns, in pixels from its
// place, where it takes no space. It has a line width pixels wide, or is
// filled when width is 0.
export class Polygon extends When {
  static width = 0;
  static color = null;
  corners = [];

  parts(value, ctx) {
    return [];
  }

  measure(value, ctx) {
    const corners = this.ask(value, ctx);
    if (corners === null) return null;
    this.corners = items(corners).map(({ x, y }) => [as_number(x), as_number(y)]);
    super.measure(value, ctx);
    return [0, 0];
  }

  draw(value, ctx) {
    const { width, color } = this.constructor;
    const { g } = ctx;
    g.beginPath();
    for (const [x, y] of this.corners) g.lineTo(this.rect.x + x, this.rect.y + y);
    g.closePath();
    if (width === 0) {
      g.fillStyle = ctx.paint(color, ctx.theme.active);
      g.fill();
    } else {
      g.strokeStyle = ctx.paint(color, ctx.theme.active);
      g.lineWidth = width;
      g.stroke();
    }
  }
}

// The first child when the viewer may see the value, which its field owner
// tells, and otherwise the second, if there is one.
export class OwnerOnly extends Layers {
  static hides = true;

  parts(value, ctx) {
    const owner = as_number(value.owner);
    const chosen = owner === -1 || ctx.viewer === "all" || ctx.viewer === owner ? 0 : 1;
    return this.nodes.slice(chosen, chosen + 1).map(([node, read]) => [node, read(value)]);
  }
}

// Places the children of layout at the center of rect.
function placeCentered(layout, rect) {
  layout.shown.forEach(([child], i) => {
    const [w, h] = layout.sizes[i];
    child.place({ x: rect.x + (rect.w - w) / 2, y: rect.y + (rect.h - h) / 2, w, h });
  });
}

// The child on the background of a button.
export class Framed extends Container {
  static shaded = true;

  measure(value, ctx) {
    return super.measure(value, ctx)?.map((n) => n + 2 * ctx.theme.padding) ?? null;
  }

  arrange() {
    return this.sizes[0] ?? [0, 0];
  }

  place(rect) {
    super.place(rect);
    placeCentered(this, rect);
  }

  draw(value, ctx) {
    fillButton(this, ctx);
    super.draw(value, ctx);
  }
}

// A button that shows its child, which receives the action that shown_action
// builds, instead of a title.
export class ContentButton extends Framed {
  // the action that a click on the button makes
  button_action = null;

  shown_action(state) {
    return null;
  }

  parts(value, ctx) {
    if (ctx.state === null) return [];
    this.button_action ??= this.shown_action(ctx.state);
    return this.nodes.map(([node, read]) => [node, read(this.button_action)]);
  }

  // A button is there also when its child shows nothing.
  measure(value, ctx) {
    return super.measure(value, ctx) ?? [2 * ctx.theme.padding, 2 * ctx.theme.padding];
  }
}

// The buttons that a click can press now.
export class LegalRow extends Row {
  static hides = true;

  parts(value, ctx) {
    const parts = super.parts(value, ctx);
    if (ctx.state === null) return parts;
    return parts.filter(([node]) => node.buttons.some((button) => prepare(ctx.state, node, button) !== null));
  }
}

// The children drawn with the sizes of the theme in the static field style
// replaced.
export class WithSizes extends Layers {
  static style = {};

  measure(value, ctx) {
    return super.measure(value, ctx.restyled(this.constructor.style));
  }

  draw(value, ctx) {
    super.draw(value, ctx.restyled(this.constructor.style));
  }
}

// The children with the look of the buttons of the theme in style replaced.
export class WithButtons extends WithSizes {}

// The child in a rectangle of at least size pixels, padding pixels away from
// its border. color and border are null for what is not drawn.
export class Boxed extends Container {
  static size = [0, 0];
  static padding = 0;
  static radius = 0;
  static color = null;
  static border = null;
  static fade = null;
  static shadow = 0;
  static centered = false;

  // what is not legal fades into the panel, unless one sees through it
  inside(ctx) {
    const color = ctx.paint(this.constructor.color);
    return color === null || color.startsWith("rgba") ? ctx : ctx.restyled({ background: color });
  }

  measure(value, ctx) {
    const { size: least, padding } = this.constructor;
    return super.measure(value, this.inside(ctx))?.map((n, i) => Math.max(least[i], n + 2 * padding)) ?? null;
  }

  arrange() {
    return this.sizes[0] ?? [0, 0];
  }

  place(rect) {
    super.place(rect);
    const { padding, centered } = this.constructor;
    if (centered) placeCentered(this, rect);
    else this.shown.forEach(([child], i) => {
      const [w, h] = this.sizes[i];
      child.place({ x: rect.x + padding, y: rect.y + padding, w, h });
    });
  }

  draw(value, ctx) {
    const { radius, fade, shadow } = this.constructor;
    this.corner = radius || null;
    const [color, border] = [this.constructor.color, this.constructor.border].map((c) => ctx.paint(c));
    if (color !== null) fillBox(ctx.g, this.rect, radius, color, ctx.paint(fade), shadow);
    if (border !== null) {
      const { x, y, w, h } = this.rect;
      ctx.g.strokeStyle = border;
      ctx.g.lineWidth = 1;
      roundedRect(ctx.g, { x: x + 0.5, y: y + 0.5, w: w - 1, h: h - 1 }, radius);
      ctx.g.stroke();
    }
    super.draw(value, this.inside(ctx));
  }
}

// The children without the marks of what can be clicked now.
export class Unmarked extends Layers {
  draw(value, ctx) {
    const marks = ctx.marks;
    ctx.marks = false;
    super.draw(value, ctx);
    ctx.marks = marks;
  }
}

// The child, which keeps the mouse from what is behind it.
export class InputBlocking extends Layers {
  draw(value, ctx) {
    // before the child, which is not behind it
    ctx.blockers.push(this);
    super.draw(value, ctx);
  }
}

// The children beside the mouse and over everything else, while the mouse
// rests on a widget whose OnHover selects a value under the static field
// selection.
export class Tooltip extends Layers {
  static selection = "";

  measure(value, ctx) {
    // drawTooltips shows it, after the rest of the frame
    ctx.tooltips.set(this, [value, ctx]);
    return null;
  }

  show(value, ctx, position, room) {
    showBeside(super.measure(value, ctx), room, position, ctx, (rect) => {
      this.place(rect);
      this.draw(value, ctx);
    });
  }
}

// Draws something of size beside the mouse at position: after it, or before
// it where there is no room. What is larger than room, the size of the canvas,
// gets smaller. It cannot be clicked, and what is under it still can.
function showBeside(size, room, position, ctx, draw) {
  if (size === null || size[0] <= 0 || size[1] <= 0) return;
  const scale = Math.min(1, room[0] / size[0], room[1] / size[1]);
  const distance = 18;
  const [x, y] = size.map((n, a) => {
    const length = n * scale;
    const after = position[a] + distance;
    const start = after + length > room[a] ? position[a] - distance - length : after;
    return Math.round(Math.max(0, Math.min(start, room[a] - length)));
  });
  const { targets, sources, marks, hints, views, blockers, frame, g } = ctx;
  Object.assign(ctx, { targets: [], sources: null, marks: false, hints: [], views: [], blockers: [], frame: null });
  g.save();
  g.translate(x, y);
  g.scale(scale, scale);
  draw({ x: 0, y: 0, w: size[0], h: size[1] });
  g.restore();
  Object.assign(ctx, { targets, sources, marks, hints, views, blockers, frame });
}

// The first child, and the second beside the mouse while it rests on the
// first.
export class WithTooltip extends Layers {
  parts(value, ctx) {
    return super.parts(value, ctx).slice(0, 1);
  }

  draw(value, ctx) {
    // what is inside comes later, so its own tooltip wins
    this.frame = ctx.frame;
    ctx.hints.push([this, value, ctx]);
    super.draw(value, ctx);
  }

  show(value, ctx, position, room) {
    const [tip, read] = this.nodes[1];
    const shown = read(value);
    showBeside(tip.measure(shown, ctx), room, position, ctx, (rect) => {
      tip.place(rect);
      tip.draw(shown, ctx);
    });
  }
}

// ---- parts that are larger or smaller

// Where the pixels of a Scaled or a Viewport are on the canvas: the pixel
// [a, b] is at [x + a * scale, y + b * scale], and shows only inside clip.
class Frame {
  constructor(x, y, scale, clip) {
    Object.assign(this, { x, y, scale, clip });
  }

  // The pixel of the frame at a position on the canvas.
  local([x, y]) {
    return [(x - this.x) / this.scale, (y - this.y) / this.scale];
  }

  // Where rect is on the canvas, without what is cut off.
  outside({ x, y, w, h }) {
    const { scale, clip } = this;
    const all = { x: this.x + x * scale, y: this.y + y * scale, w: w * scale, h: h * scale };
    if (clip === null) return all;
    const [left, top] = [Math.max(all.x, clip.x), Math.max(all.y, clip.y)];
    return {
      x: left, y: top,
      w: Math.max(0, Math.min(all.x + all.w, clip.x + clip.w) - left),
      h: Math.max(0, Math.min(all.y + all.h, clip.y + clip.h) - top),
    };
  }

  // Draws in it what draw does, when the canvas is that of another Frame.
  static draw(g, x, y, scale, clip, draw) {
    g.save();
    if (clip !== null) {
      g.beginPath();
      g.rect(clip.x, clip.y, clip.w, clip.h);
      g.clip();
    }
    g.translate(x, y);
    g.scale(scale, scale);
    draw();
    g.restore();
  }
}

// The child, whose pixels start at x and y and are scale times as large.
class Resized extends Layers {
  // Draws the child, cut off outside clip unless that is null.
  drawAt(value, ctx, x, y, scale, clip) {
    const outer = ctx.frame ?? new Frame(0, 0, 1, null);
    this.frame = ctx.frame;
    ctx.frame = new Frame(outer.x + x * outer.scale, outer.y + y * outer.scale, scale * outer.scale,
      clip === null ? outer.clip : outer.outside(clip));
    Frame.draw(ctx.g, x, y, scale, clip, () => super.draw(value, ctx));
    ctx.frame = this.frame;
  }

  place(rect) {
    super.place({ x: 0, y: 0, w: rect.w, h: rect.h });
    this.rect = rect;
  }

  // the child has pixels of another size
  outline(ctx, color, width, inset = 0) {
    Node.prototype.outline.call(this, ctx, color, width, inset);
  }
}

// The child, percent as large as it is.
export class Scaled extends Resized {
  static percent = 100;

  measure(value, ctx) {
    return super.measure(value, ctx)?.map((n) => Math.ceil(n * this.constructor.percent / 100)) ?? null;
  }

  draw(value, ctx) {
    this.drawAt(value, ctx, this.rect.x, this.rect.y, this.constructor.percent / 100, null);
  }
}

// A window of size pixels onto the child, which the mouse makes larger and
// moves. most is how large the child gets, in percent, and start how large it
// is at first, or 0 to show all of it. What the player sees is no part of the
// game.
export class Viewport extends Resized {
  static size = [0, 0];
  static most = 400;
  static start = 0;
  // the scale of the child and its pixel in the corner, or null before the
  // player changed them
  view = null;

  measure(value, ctx) {
    this.whole = super.measure(value, ctx);
    return this.whole && this.constructor.size;
  }

  // Finds out what shows now, within what is possible.
  settle() {
    const { size, most, start } = this.constructor;
    const all = Math.min(...size.map((n, a) => n / Math.max(1, this.whole[a])));
    this.least = Math.min(1, all);
    this.largest = Math.max(this.least, most / 100);
    const { scale: wanted, at } = this.view ?? { scale: start / 100, at: null };
    const scale = Math.min(this.largest, Math.max(this.least, wanted));
    this.now = {
      scale,
      at: size.map((n, a) => {
        const rest = this.whole[a] - n / scale;
        return rest <= 0 || at === null ? rest / 2 : Math.min(rest, Math.max(0, at[a]));
      }),
    };
    if (this.view !== null) this.view = this.now;
  }

  // Shows the pixel at of the child in the corner. Returns whether that is
  // something else than before.
  show(scale, at) {
    const before = this.now;
    this.view = { scale, at };
    this.settle();
    return before.scale !== this.now.scale || before.at.some((n, a) => Math.abs(n - this.now.at[a]) > 1e-6);
  }

  // Makes the child factor times as large, around a position.
  zoom(position, factor) {
    return this.zoomTo(position, this.now.scale * factor);
  }

  zoomTo([x, y], wanted) {
    const { scale, at } = this.now;
    const next = Math.min(this.largest, Math.max(this.least, wanted));
    if (next === scale) return false;
    return this.show(next, [x - this.rect.x, y - this.rect.y].map((n, a) => at[a] + n / scale - n / next));
  }

  move(by) {
    const { scale, at } = this.now;
    return this.show(scale, at.map((n, a) => n - by[a] / scale));
  }

  reset() {
    const before = this.view;
    this.view = null;
    return before !== null;
  }

  // Goes a part of the way to a scale, around a position. Returns whether it
  // is there.
  approach(position, wanted, part) {
    const next = wanted * (this.now.scale / wanted) ** (1 - part);
    const there = Math.abs(Math.log(next / wanted)) < 0.001;
    this.zoomTo(position, there ? wanted : next);
    return there;
  }

  // Goes a part of the way to what showed at first. Returns whether it is
  // there.
  approachStart(part) {
    const { size } = this.constructor;
    const middle = ({ scale, at }) => at.map((n, a) => n + size[a] / 2 / scale);
    const before = this.now;
    this.view = null;
    this.settle();
    const scale = this.now.scale * (before.scale / this.now.scale) ** (1 - part);
    const [from, to] = [middle(before), middle(this.now)];
    const now = from.map((n, a) => n + (to[a] - n) * part);
    if (Math.abs(Math.log(scale / this.now.scale)) < 0.001 && now.every((n, a) => Math.abs(n - to[a]) * scale < 0.3)) return true;
    this.show(scale, now.map((n, a) => n - size[a] / 2 / scale));
    return false;
  }

  // Whether some of the child is cut off.
  get movable() {
    return this.whole.some((n, a) => n * this.now.scale > this.constructor.size[a] + 1e-6);
  }

  draw(value, ctx) {
    this.settle();
    ctx.views.push(this);
    const { x, y } = this.rect;
    const { scale, at } = this.now;
    this.drawAt(value, ctx, x - at[0] * scale, y - at[1] * scale, scale, this.rect);
  }
}

// The Viewports at position, the topmost first.
function viewsAt(ctx, position) {
  return ctx.views.filter((view) => reaches(ctx, view, position)).reverse();
}

// Makes what a Viewport shows at position factor times as large. Returns
// whether something changed.
export function zoomAt(ctx, position, factor) {
  return viewsAt(ctx, position).some((view) => view.zoom(view.frame?.local(position) ?? position, factor));
}

// How soon a SmoothZoom is there: two thirds of the way in this time, in
// milliseconds.
const GLIDE = 60;

// Changes what a Viewport shows over some frames, as the wheel of a mouse does,
// whose steps are large. step goes on with it, once a frame while active.
export class SmoothZoom {
  constructor(ctx) {
    this.ctx = ctx;
    this.view = null;
  }

  get active() {
    return this.view !== null;
  }

  // the scale that view will have
  goal(view) {
    return view === this.view && this.scale !== null ? this.scale : view.now.scale;
  }

  start(view, position, scale) {
    if (view !== this.view) this.since = this.ctx.clock.now();
    Object.assign(this, { view, position, scale });
  }

  // As zoomAt. Returns whether the Viewport there changes, or still does.
  zoom(position, factor) {
    const views = viewsAt(this.ctx, position);
    const view = views.find((view) => factor > 1 ? this.goal(view) < view.largest : this.goal(view) > view.least);
    if (view === undefined) return views.includes(this.view);
    this.start(view, position, Math.min(view.largest, Math.max(view.least, this.goal(view) * factor)));
    return true;
  }

  // As resetView.
  reset(position) {
    const [view] = viewsAt(this.ctx, position);
    if (view === undefined || view.view === null) return false;
    this.start(view, position, null);
    return true;
  }

  stop() {
    this.view = null;
  }

  // Returns whether something changed.
  step() {
    const { ctx: { clock }, view, position, scale } = this;
    if (view === null) return false;
    const now = clock.now();
    const part = clock.moving ? 1 - Math.exp((this.since - now) / GLIDE) : 1;
    this.since = now;
    if (scale === null ? view.approachStart(part) : view.approach(view.frame?.local(position) ?? position, scale, part)) this.view = null;
    return true;
  }
}

// The Viewport at position that shows only a part of its child, to give to
// drag, or null.
export function grab(ctx, position) {
  return viewsAt(ctx, position).find((view) => view.movable) ?? null;
}

// Moves what view shows by pixels of the canvas. Returns whether something
// changed.
export function drag(view, by) {
  return view.move(by.map((n) => n / (view.frame?.scale ?? 1)));
}

// Shows again what the Viewport at position showed at first. Returns whether
// something changed.
export function resetView(ctx, position) {
  return viewsAt(ctx, position)[0]?.reset() ?? false;
}

// Where the Viewports are on the canvas, the topmost last, and what the mouse
// can do there now, for a page that decides whether to scroll instead. blocked
// are the places where an InputBlocking is in front of it.
export function viewsOf(ctx) {
  return ctx.views.map((view) => ({
    ...placeOf(view), closer: view.now.scale < view.largest, farther: view.now.scale > view.least, moves: view.movable,
    blocked: ctx.blockers.slice(view.after).map(placeOf),
  }));
}

// ---- animations: what they show takes no space, and no clicks

// Plays what the function of the game returns for the action called before
// when it is about to be applied: a value or, with many, several. Each is shown
// by item, a [class, fields] pair.
export class Animation extends Node {
  static before = "";
  static function = "";
  static many = false;
  static item = null;

  constructor(indices) {
    super(indices);
    // the widget, the value and the start of each one that plays
    this.playing = [];
    this.shown = [];
    this.sizes = [];
  }

  // Plays what the function returns for action, if it is the one.
  start(state, action, now) {
    const { before, function: name, many, item: [make, access] } = this.constructor;
    const held = action instanceof state.rl[before] ? action
      : typeof action.as === "function" && action.kind === before ? action.as(before) : null;
    if (held === null) return;
    const result = ask(state, name, state.game, held);
    if (result === null) return;
    for (const value of many ? items(result) : [result]) {
      // elements are views into the result, which must stay alive
      this.playing.push({ node: new make(this.indices), value: reader(access)(value), start: now, result });
    }
  }

  measure(value, ctx) {
    ctx.animations.push(this);
    const { clock } = ctx;
    const now = clock.now();
    this.shown = [];
    this.sizes = [];
    this.playing = this.playing.filter(({ node, value: shown, start }) => {
      Object.assign(clock, { elapsed: now - start, progress: 0, running: false });
      const size = node.measure(shown, ctx);
      if (clock.running && size !== null) {
        this.shown.push([node, shown]);
        this.sizes.push(size);
      }
      return clock.running;
    });
    return [0, 0];
  }

  place(rect) {
    super.place(rect);
    this.shown.forEach(([node], i) => {
      const [w, h] = this.sizes[i];
      node.place({ x: rect.x, y: rect.y, w, h });
    });
  }

  draw(value, ctx) {
    const { targets, sources, blockers, marks } = ctx;
    ctx.targets = [];
    ctx.sources = null;
    ctx.blockers = [];
    ctx.marks = false;
    for (const [node, shown] of this.shown) node.draw(shown, ctx);
    ctx.targets = targets;
    ctx.sources = sources;
    ctx.blockers = blockers;
    ctx.marks = marks;
  }
}

// Starts the Animations of the frames of ctx when state applies their actions.
export function animate(ctx, state) {
  state.before_step = (action) => {
    for (const animation of [...ctx.animations]) animation.start(state, action, ctx.clock.now());
  };
}

// The child for milliseconds, while the progress goes from 0 to 1000.
export class Lasts extends Layers {
  static milliseconds = 1;

  measure(value, ctx) {
    const { clock } = ctx;
    const { milliseconds } = this.constructor;
    if (clock.elapsed >= milliseconds) return null;
    clock.running = true;
    const { progress } = clock;
    clock.progress = Math.floor(clock.elapsed * 1000 / milliseconds);
    const size = super.measure(value, ctx);
    clock.progress = progress;
    return size;
  }
}

// The child, milliseconds later.
export class Delayed extends Layers {
  static milliseconds = 0;

  measure(value, ctx) {
    const { clock } = ctx;
    const { milliseconds } = this.constructor;
    if (clock.elapsed < milliseconds) {
      clock.running = true;
      return null;
    }
    clock.elapsed -= milliseconds;
    const size = super.measure(value, ctx);
    clock.elapsed += milliseconds;
    return size;
  }
}

// The pixel in the fields x and y of position.
function point({ x, y }) {
  return [as_number(x), as_number(y)];
}

// The child centered at the pixel that position returns.
class Moving extends Container {
  position(value, ctx) {
    return [0, 0];
  }

  measure(value, ctx) {
    this.at = super.measure(value, ctx) && this.position(value, ctx);
    return this.at && [0, 0];
  }

  arrange() {
    return [0, 0];
  }

  place(rect) {
    super.place(rect);
    placeCentered(this, { x: rect.x + this.at[0], y: rect.y + this.at[1], w: 0, h: 0 });
  }
}

// From the pixel in the field start to that in end.
export class Travels extends Moving {
  static start = "";
  static end = "";

  position(value, ctx) {
    const [x, y] = point(field(value, this.constructor.start));
    const [toX, toY] = point(field(value, this.constructor.end));
    const done = ctx.clock.progress / 1000;
    return [x + (toX - x) * done, y + (toY - y) * done];
  }
}

// From the pixel in the field start, up by pixels.
export class Rises extends Moving {
  static start = "";
  static pixels = 0;

  position(value, ctx) {
    const { start, pixels } = this.constructor;
    const [x, y] = point(field(value, start));
    return [x, y - pixels * ctx.clock.progress / 1000];
  }
}

// At the pixel the function of the game returns for the progress.
export class Follows extends Moving {
  static function = "";

  position(value, ctx) {
    const position = ask(ctx.state, this.constructor.function, value, ctx.clock.progress);
    return position && point(position);
  }
}

// A circle around the pixel in the field start, growing to radius.
export class Expands extends Node {
  static start = "";
  static radius = 0;
  static width = 0;
  static color = null;

  measure(value, ctx) {
    this.at = point(field(value, this.constructor.start));
    this.size = this.constructor.radius * ctx.clock.progress / 1000;
    return [0, 0];
  }

  draw(value, ctx) {
    const { width, color } = this.constructor;
    const [x, y] = [this.rect.x + this.at[0], this.rect.y + this.at[1]];
    drawCircle(ctx.g, { x, y, w: 0, h: 0 }, this.size, Math.min(width, this.size), ctx.paint(color, ctx.theme.active));
  }
}

// The whole game: the static field child is a [class, fields] pair, and theme
// the colors that replace those of defaultTheme.
export class Root extends Layers {
  static theme = {};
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

  parts(value, ctx) {
    return this.items.map((node, i) => [node, this.read(value.at(i))]);
  }

  arrange() {
    this.cell = [0, 1].map((a) => Math.max(0, ...this.sizes.map((size) => size[a])));
    const { columns, count } = this.constructor;
    const rows = Math.ceil(count / columns);
    return [columns, rows].map((n, a) => Math.max(0, n * this.cell[a] + this.gap * (n - 1)));
  }

  place(rect) {
    super.place(rect);
    const [w, h] = this.cell;
    const columns = this.constructor.columns;
    this.shown.forEach(([child], k) => {
      const row = Math.floor(this.kept[k] / columns);
      const column = this.kept[k] % columns;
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

    parts(value, ctx) {
      const found = items(value);
      while (this.items.length < found.length) {
        this.items.push(new this.constructor.item[0]([...this.indices, this.items.length]));
      }
      return found.map((element, i) => [this.items[i], this.read(element)]);
    }
  };
}

// Moves the elements of a layout, a Scatter or a Placed, from where they were
// to where they have just been placed. They take the milliseconds in the
// static field glides. An element is known by its number, and one that was not
// there before starts at its place.
class Glide {
  // the last place of each element, with where it left from and when
  places = new Map();

  apply(layout, { clock }) {
    const { glides } = layout.constructor;
    const now = clock.now();
    const before = this.places;
    this.places = new Map();
    layout.playing = [];
    for (const [child] of layout.shown) {
      const { x, y, w, h } = child.rect;
      // centers, since what an element shows can change its size
      const to = [x + w / 2 - layout.rect.x, y + h / 2 - layout.rect.y];
      const number = child.indices.at(-1);
      let place = before.get(number);
      if (!place || !clock.moving) place = { from: to, to, start: -Infinity };
      else if (to.some((n, a) => n !== place.to[a])) place = { from: this.at(place, now, glides), to, start: now };
      this.places.set(number, place);
      if (now - place.start >= glides) continue;
      const [left, top] = this.at(place, now, glides);
      child.place({ x: x + left - to[0], y: y + top - to[1], w, h });
      layout.playing.push(number);
    }
  }

  // Where an element is now. It starts and stops slowly.
  at({ from, to, start }, now, glides) {
    const done = Math.min(1, Math.max(0, (now - start) / glides));
    const part = done * done * (3 - 2 * done);
    return to.map((n, a) => from[a] + (n - from[a]) * part);
  }
}

// A layout of elements that can move to their new places, as in a Glides.
function gliding(base) {
  return class extends base {
    static glides = 0;
    // the numbers of the elements that move, as an Animation has what it plays
    playing = [];
    glide = new Glide();

    measure(value, ctx) {
      this.ctx = ctx;
      if (this.constructor.glides !== 0) ctx.animations.push(this);
      return super.measure(value, ctx);
    }

    // It moves because of a new position, and not because of an action.
    start(state, action, now) {}

    place(rect) {
      super.place(rect);
      if (this.constructor.glides !== 0) this.glide.apply(this, this.ctx);
    }
  };
}

// The elements one under the other.
export class List extends elements(Column) {}

// The elements on the squares of a grid of cells of the theme, at the column
// and row their fields x and y hold. It takes no space, so that in Layers
// the elements appear over a grid.
class Squares extends elements(Layout) {
  static x = "";
  static y = "";

  measure(value, ctx) {
    super.measure(value, ctx);
    this.pitch = ctx.theme.square_size + ctx.theme.gap;
    this.side = ctx.theme.square_size;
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
      const [column, row] = this.at[this.kept[i]];
      child.place({ x: rect.x + column * this.pitch, y: rect.y + row * this.pitch, w: this.side, h: this.side });
    });
  }
}

export class Scatter extends gliding(Squares) {}

// Children centered at the pixels in at, one for each of the parts, counted
// from the top left corner of the layout, where those at the same pixel are
// put side by side. It takes no space.
class Centered extends Layout {
  arrange() {
    return [0, 0];
  }

  place(rect) {
    super.place(rect);
    const groups = new Map();
    this.shown.forEach(([child], i) => {
      const [x, y] = this.at[this.kept[i]];
      const key = this.constructor.stack ? i : `${x},${y}`;
      if (!groups.has(key)) groups.set(key, { x, y, children: [] });
      groups.get(key).children.push([child, this.sizes[i]]);
    });
    for (const { x, y, children } of groups.values()) {
      const width = children.reduce((sum, [, [w]]) => sum + w, 0) + this.gap * (children.length - 1);
      let left = rect.x + x - Math.floor(width / 2);
      for (const [child, [w, h]] of children) {
        child.place({ x: left, y: rect.y + y - Math.floor(h / 2), w, h });
        left += w + this.gap;
      }
    }
  }
}

// The elements at the pixels that position gives, with functions of the
// game, for the element at i. An element is not shown while the precondition
// of one of them does not hold.
class Pixels extends elements(Centered) {
  position(state, i) {
    return [null, null];
  }

  parts(value, ctx) {
    this.at = [];
    if (ctx.state === null) return [];
    return super.parts(value, ctx).filter((part, i) => {
      const position = this.position(ctx.state, i);
      if (position.includes(null)) return false;
      this.at.push(position);
      return true;
    });
  }
}

export class Placed extends gliding(Pixels) {}

// ---- targets for the legal values of an action

// A target for an action with the values choices of its free arguments. The
// static field content is a [class, fields] pair, which shows the action.
export class Spot extends Layers {
  static content = null;
  // a spot is only there while it is legal, so nothing else tells it
  static marked = false;

  constructor(indices, choices) {
    super(indices, [["shown_content", ...new.target.content]]);
    this.choices = choices;
  }

  position(state) {
    return [null, null];
  }
}

// Every choice of a value from each of the [low, high] pairs.
function product(ranges) {
  let choices = [[]];
  for (const [low, high] of ranges) {
    const values = Array.from({ length: high - low }, (_, i) => low + i);
    choices = choices.flatMap((choice) => values.map((value) => [...choice, value]));
  }
  return choices;
}

// A target of the class item for each legal choice among values, the values
// of each free argument of an action.
export class Spots extends Centered {
  // the name of the action
  static makes = "";
  static values = [];
  static item = null;

  constructor(indices) {
    super(indices);
    const { values, item } = this.constructor;
    this.items = product(values).map((choices) => new item(indices, choices));
    this.moment = null;
  }

  parts(value, ctx) {
    if (ctx.state === null) return [];
    // the legal actions only change with a move
    const now = moment(ctx.state);
    if (now !== this.moment) {
      this.moment = now;
      this.legal = [];
      this.at = [];
      // nearly always the game waits for other actions, which is much faster
      // to find out than that none of these is legal
      if (!waitsFor(ctx.state, this.constructor.makes)) return this.legal;
      for (const spot of this.items) {
        const action = prepare(ctx.state, spot, 1);
        if (action === null) continue;
        const position = spot.position(ctx.state);
        if (position.includes(null)) continue;
        this.legal.push([spot, action]);
        this.at.push(position);
      }
    }
    return this.legal;
  }
}

// Whether the action called name is one of those the game waits for, which can
// still be illegal with every argument, or whether that is not known.
function waitsFor(state, name) {
  const { resumption_group } = state.rl;
  const Groups = state.rl[`Resumption${gameName(state)}Action`];
  const groups = Groups?._members;
  if (groups === undefined || resumption_group === undefined) return true;
  const group = as_number(resumption_group(new Groups(), state.game.resume_index));
  if (group < 0) return false;
  const actions = state.rl[groups[group].kind]?._members;
  return actions === undefined || actions.some(({ kind }) => kind === name);
}

// ---- the list of legal actions

// A legal action, which a click applies.
class ActionItem extends Node {
  static buttons = [1];

  constructor(move, text) {
    super([]);
    this.move = move;
    this.text = text;
  }

  measure(value, ctx) {
    const [w, h] = ctx.textSize(this.text);
    return [w + 2 * ctx.theme.padding, h + ctx.theme.padding];
  }

  draw(value, ctx) {
    const { x, y, h } = this.rect;
    ctx.g.fillStyle = ctx.theme.cell;
    roundedRect(ctx.g, this.rect, 4);
    ctx.g.fill();
    ctx.write(this.text, x + ctx.theme.padding, y + h / 2, "left");
  }

  action(state, button) {
    return this.move;
  }
}

// Every action that is legal now, in columns of at most rows actions, each
// applied by a click. It needs enumerate and to_string of the actions of the
// game, which a program built with --entry=learn has.
export class ActionList extends Layout {
  static rows = 18;
  static style = { font_size: 20, padding: 4, gap: 3 };

  constructor(state) {
    super([]);
    this.state = state;
    const rl = state.rl;
    if (!enumerates(state)) {
      throw new Error("the list of actions needs enumerate and to_string of the actions: build the game with --entry=learn");
    }
    // the actions are views into the vector, which must stay alive
    this.actions = rl.enumerate(new (anyAction(state))());
    this.items = this.actions.toArray().map((move) => new ActionItem(move, `${rl.to_string(move)}`));
    this.moment = null;
  }

  parts(value, ctx) {
    const now = moment(this.state);
    if (now !== this.moment) {
      this.moment = now;
      this.legal = this.items.filter((item) => prepare(this.state, item, 1) !== null);
    }
    return this.legal.map((item) => [item, value]);
  }

  measure(value, ctx) {
    return super.measure(value, ctx.restyled(ActionList.style));
  }

  draw(value, ctx) {
    super.draw(value, ctx.restyled(ActionList.style));
  }

  arrange() {
    const rows = this.constructor.rows;
    this.columns = [];
    for (let i = 0; i < this.sizes.length; i += rows) this.columns.push(this.sizes.slice(i, i + rows));
    this.widths = this.columns.map((column) => Math.max(...column.map(([w]) => w)));
    const heights = this.columns.map((column) => column.reduce((sum, [, h]) => sum + h, 0) + this.gap * (column.length - 1));
    const width = this.widths.reduce((sum, w) => sum + w, 0) + this.gap * Math.max(0, this.widths.length - 1);
    return [width, Math.max(0, ...heights)];
  }

  place(rect) {
    super.place(rect);
    const rows = this.constructor.rows;
    let x = rect.x;
    this.columns.forEach((column, c) => {
      let y = rect.y;
      column.forEach(([, h], r) => {
        this.shown[c * rows + r][0].place({ x, y, w: this.widths[c], h });
        y += h + this.gap;
      });
      x += this.widths[c] + this.gap;
    });
  }
}

// The interface of the game with the list of legal actions beside it.
class WithActionList extends Row {
  constructor(root, state) {
    super([], []);
    this.nodes = [[root, (value) => value], [new ActionList(state), (value) => value]];
  }
}

// ---- clicks

// Draws child, then marks it if a click on it is legal now.
export function drawChild(child, value, ctx) {
  const known = ctx.sources !== null && child.constructor.source !== undefined;
  // The whole face of an action button, including its caption, is one target.
  const whole = child instanceof ContentButton;
  if (known && !whole) ctx.sources.push(child);
  child.frame = ctx.frame;
  child.draw(value, ctx);
  if (known && whole) ctx.sources.push(child);
  child.after = ctx.blockers.length;
  if (ctx.state !== null && child.is_selected(ctx.state)) child.outline(ctx, ctx.theme.selected, 3);
  if (child.buttons.length === 0) return;
  ctx.targets.push(child);
  // only the mouse over it matters
  if (!child.buttons.some((b) => b !== 0)) return;
  if (ctx.state === null || !ctx.marks || !child.constructor.marked) return;
  const enabled = child.buttons.filter((b) => b !== 0 && prepare(ctx.state, child, b) !== null);
  const g = ctx.g;
  const r = child.rect;
  if (enabled.length === 0 && child.constructor.shaded) {
    g.globalAlpha = 165 / 255;
    g.fillStyle = ctx.theme.background;
    roundedRect(g, r, child.corner ?? 0);
    g.fill();
    g.globalAlpha = 1;
  }
  if (enabled.includes(1)) child.outline(ctx, ctx.theme.active, 2, 1);
  // Keep the second cue visible when both buttons are legal.
  if (enabled.includes(3)) child.outline(ctx, ctx.theme.secondary, 2, 3);
}

// What clicking node with button would do now, or null when it is not legal,
// as nothing is while a program has the turn.
export function prepare(state, node, button) {
  if (state.is_done() || state.busy) return null;
  const effect = node.action(state, button);
  if (effect === null || typeof effect === "function") return effect;
  return state.can_apply(effect) ? effect : null;
}

function inside(rect, [x, y]) {
  return x >= rect.x && y >= rect.y && x < rect.x + rect.w && y < rect.y + rect.h;
}

// Whether node is at a position on the canvas.
function covers({ rect, frame }, position) {
  if (frame === null) return inside(rect, position);
  return (frame.clip === null || inside(frame.clip, position)) && inside(rect, frame.local(position));
}

// Whether the mouse at a position is over node, with no InputBlocking between.
function reaches(ctx, node, position) {
  return covers(node, position) && !ctx.blockers.slice(node.after).some((blocker) => covers(blocker, position));
}

// Where node is on the canvas, without what a Viewport cuts off.
export function placeOf({ rect, frame }) {
  return frame === null ? rect : frame.outside(rect);
}

// Marks node with a line, over the finished frame.
export function outline(ctx, node, color, width) {
  const { frame } = node;
  if (frame === null) node.outline(ctx, color, width);
  else Frame.draw(ctx.g, frame.x, frame.y, frame.scale, frame.clip, () => node.outline(ctx, color, width));
}

// The topmost widget at position where a click with button is legal now,
// with what the click would do, so that a unit standing on a square does not
// hide the moves of the square.
export function hit(ctx, position, button, state) {
  for (let i = ctx.targets.length - 1; i >= 0; i--) {
    const node = ctx.targets[i];
    if (!node.buttons.includes(button) || !reaches(ctx, node, position)) continue;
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
  if (typeof effect === "function") {
    effect();
    state.version++;
  } else state.step(effect);
  return true;
}

// ---- the rules behind the widgets

// A class with the source of one of its uses: what it shows, as
// "Game.board[i0]", the position of its scene rule, as "ui.rl:12:5", and those
// of its events by mouse button, where 0 is the mouse over it. Two uses of one
// class can have different rules.
export function located(type, path, scene, ...events) {
  const known = class extends type {};
  Object.defineProperty(known, "name", { value: type.name });
  known.source = { path, scene, events: Object.fromEntries(events) };
  return known;
}

// The class of a generated button of action. Its source also names the list
// that it comes from, ActionButtons or LegalButtons, which is somewhere after
// the start of the scene rule.
export function locatedButton(type, list, action, scene) {
  const known = located(type, action, scene, [1, scene]);
  known.source.list = list;
  return known;
}

// The innermost widget at position with the place of its scene rule, or with
// event, of the rule for a click on it. Needs a list in ctx.sources before the
// frame is drawn, and classes of javascript_classes_with_sources. Answers
// { node, location, path, list }, with the indices in the path, or null.
export function sourceAt(ctx, position, event = false) {
  for (const node of (ctx.sources ?? []).toReversed()) {
    const { path, scene, events, list = null } = node.constructor.source;
    const location = event ? events[1] || events[3] || events[0] : scene;
    if (!location || !reaches(ctx, node, position)) continue;
    return { node, location, list, path: path.replace(/\[i(\d+)\]/g, (whole, i) => (i in node.indices ? `[${node.indices[i]}]` : whole)) };
  }
  return null;
}

// ---- frames

// What the widgets need of a game: the generated wrapper, the game, and
// applying actions to it.
export function gameState(rl, game) {
  return {
    rl,
    game,
    // the values Select clicks chose, by name
    selection: {},
    // counts the changes of the game, for those who keep what they computed
    // from it
    version: 0,
    // whether a program has the turn
    busy: false,
    is_done: () => game.is_done(),
    can_apply: (action) => rl.can_apply(action, game),
    // called with each action that is about to be applied, while the game is
    // still as it was before, for those who show what happens
    before_step: null,
    step(action) {
      this.before_step?.(action);
      rl.apply(action, game);
      this.version++;
    },
  };
}

// ---- players that are not at the mouse

const CHANCE = -1;

// The player who has the turn, CHANCE when nobody does, or null when the game
// is over.
export function currentPlayer(state) {
  if (state.is_done()) return null;
  const { get_current_player } = state.rl;
  return get_current_player === undefined ? 0 : as_number(get_current_player(state.game));
}

// Whether the actions of the game can be listed.
function enumerates(state) {
  return typeof state.rl.enumerate === "function" && typeof anyAction(state) === "function";
}

// The name of the class of the game, which those of its actions contain.
function gameName(state) {
  return state.game.constructor._rlName ?? "Game";
}

// The class that holds any action of the game.
function anyAction(state) {
  return state.rl[`Any${gameName(state)}Action`];
}

// The player that the function name of the game chooses for. It takes a copy
// of the game, the player who has the turn and a random number, and returns
// an AnyGameAction.
export function rulebookPlayer(rl, name, random = Math.random) {
  const choose = exported(rl, name);
  if (typeof choose !== "function") {
    throw new Error(`rl:${name} needs a function ${name}(Game game, Int player, Int random) -> AnyGameAction in the game`);
  }
  return (state) => {
    const game = state.game.clone();
    try {
      return choose(game, currentPlayer(state), Math.floor(random() * 2 ** 31));
    } finally {
      game.dispose();
    }
  };
}

// Plays the turns of chance, at random, and those of the seats given to a
// program: a function from the state and its legal actions to one of them,
// "random", or "rl:" and the name of a function of the game, as in
// rulebookPlayer.
// Each move comes after delay milliseconds, while which nothing can be
// clicked. random returns numbers as Math.random does, and moved is called
// after each move. Without chance, or without enumerate of the actions,
// which a program built with --entry=learn has, its turns are left to the
// mouse.
export class Players {
  constructor(state, moved, { seats = {}, delay = 500, random = Math.random, chance = true } = {}) {
    this.state = state;
    this.moved = moved;
    this.delay = delay;
    const anyLegal = (_, legal) => legal[Math.floor(random() * legal.length)];
    // the programs that need no list of the legal actions
    this.alone = new Set();
    this.seats = {};
    for (const [seat, who] of Object.entries(seats)) {
      if (who === "random") this.seats[seat] = anyLegal;
      else if (typeof who === "function") this.seats[seat] = who;
      else if (typeof who === "string" && who.startsWith("rl:")) {
        this.seats[seat] = rulebookPlayer(state.rl, who.slice(3), random);
        this.alone.add(this.seats[seat]);
      } else throw new Error(`player ${seat} is a function, "random" or "rl:" and the name of a function, not ${who}`);
    }
    if (chance && enumerates(state)) this.seats[CHANCE] ??= anyLegal;
    this.timer = null;
    this.actions = null;
  }

  // The legal actions, which need enumerate of the actions of the game.
  legal() {
    const { rl } = this.state;
    if (this.actions === null) {
      if (!enumerates(this.state)) {
        throw new Error("programs need enumerate of the actions: build the game with --entry=learn");
      }
      // the actions are views into the vector, which must stay alive
      this.vector = rl.enumerate(new (anyAction(this.state))());
      this.actions = this.vector.toArray();
    }
    return this.actions.filter((action) => this.state.can_apply(action));
  }

  // Called after the game changed: plays a move later if a program has the
  // turn.
  update() {
    const player = currentPlayer(this.state);
    const program = this.seats[player];
    this.state.busy = program !== undefined;
    clearTimeout(this.timer);
    if (program === undefined) return;
    this.timer = setTimeout(() => {
      const action = program(this.state, this.alone.has(program) ? null : this.legal());
      if (!action || !this.state.can_apply(action)) {
        throw new Error(`the program of player ${player} did not choose a legal action`);
      }
      this.state.step(action);
      this.moved();
    }, this.delay);
  }
}

// Makes the OnHover of the topmost widget at position that has one. Returns
// whether it changed something.
export function lookAt(ctx, state, position) {
  const node = ctx.targets.findLast((target) => target.buttons.includes(0) && reaches(ctx, target, position));
  const effect = node?.action(state, 0) ?? null;
  const pointed = effect?.pointed ?? null;
  const changed = pointed !== null && state.selection[pointed[0]] !== pointed[1];
  effect?.();
  const hint = hintAt(ctx, position);
  const over = hint ? JSON.stringify([hint[0].rect, hint[0].frame]) : "";
  if (`${pointed}` !== `${ctx.pointed}` || over !== ctx.over) ctx.since = performance.now();
  ctx.pointed = pointed;
  ctx.over = over;
  return changed;
}

// The topmost WithTooltip at position, with its value and its context.
function hintAt(ctx, position) {
  return ctx.hints.findLast(([node]) => reaches(ctx, node, position));
}

// Draws over the frame the tooltips of what the mouse, at position, rests on.
// room is the size of the canvas.
export function drawTooltips(ctx, position, room) {
  if (performance.now() - ctx.since < ctx.tooltipDelay) return;
  const [hint, shown, around] = hintAt(ctx, position) ?? [];
  hint?.show(shown, around, position, room);
  if (ctx.pointed === null) return;
  for (const [tooltip, [value, styled]] of [...ctx.tooltips]) {
    if (tooltip.constructor.selection === ctx.pointed[0]) tooltip.show(value, styled, position, room);
  }
}

export function canvasSize(root, value, ctx) {
  const pad = ctx.theme.padding;
  ctx.look(ctx.state);
  ctx.tooltips.clear();
  ctx.animations.length = 0;
  const [w, h] = root.measure(value, ctx) ?? [0, 0];
  return [Math.max(1, w + 2 * pad), Math.max(1, h + 2 * pad)];
}

// Lays root out for value inside the padding of the canvas and draws it.
export function draw(root, value, ctx, state = null) {
  const pad = ctx.theme.padding;
  ctx.look(state);
  ctx.tooltips.clear();
  ctx.animations.length = 0;
  const [w, h] = root.measure(value, ctx) ?? [0, 0];
  root.place({ x: pad, y: pad, w, h });
  ctx.targets.length = 0;
  if (ctx.sources !== null) ctx.sources.length = 0;
  ctx.hints.length = 0;
  ctx.views.length = 0;
  ctx.blockers.length = 0;
  ctx.frame = null;
  // a background can be transparent
  ctx.g.clearRect(0, 0, ctx.canvas.width, ctx.canvas.height);
  ctx.g.fillStyle = ctx.theme.background;
  ctx.g.fillRect(0, 0, ctx.canvas.width, ctx.canvas.height);
  root.draw(value, ctx);
}

function hover(root, ctx, position) {
  for (const button of [1, 3]) {
    const [node] = hit(ctx, position, button, ctx.state);
    if (node !== null) {
      outline(ctx, node, ctx.theme.hover, 3);
      return;
    }
  }
}

// How far the mouse moves with its button down before that is no click, in
// pixels, and how soon a second click makes it a double one, in milliseconds.
const STILL = 5;
const DOUBLE = 400;

function distance([x, y], [a, b]) {
  return Math.hypot(x - a, y - b);
}

// Calls click with the position and the button of each click on canvas, and
// changes what the Viewports of ctx show: the wheel or two fingers make it
// larger, dragging moves it, and two clicks on nothing show all of it again.
// position returns where an event is, and moved is called after a change.
// glide does what takes some frames.
function listen(ctx, canvas, position, glide, click, moved) {
  // the Viewport under the button or the finger that is down
  let held = null;
  // the distance and the middle of two fingers
  let pinch = null;
  let last = null;
  const press = (at) => {
    // the click on nothing before this one
    const before = last;
    last = null;
    if (hit(ctx, at, 1, ctx.state)[0] === null) {
      if (before !== null && performance.now() - before.time < DOUBLE && distance(at, before.at) < 4 * STILL) {
        if (glide.reset(at)) moved();
        return;
      }
      last = { time: performance.now(), at };
    }
    click(at, 1);
  };
  const hold = (at) => {
    const view = grab(ctx, at);
    if (view !== null && glide.scale === null) glide.stop();
    held = view && { view, from: at, at, dragged: false };
    return held !== null;
  };
  const pull = (at) => {
    held.dragged ||= distance(at, held.from) > STILL;
    if (!held.dragged) return;
    const by = [at[0] - held.at[0], at[1] - held.at[1]];
    held.at = at;
    if (drag(held.view, by)) moved();
  };
  canvas.addEventListener("mousedown", (event) => {
    if (event.button === 2) click(position(event), 3);
    // what can be dragged waits for the button to go up
    else if (event.button === 0 && !hold(position(event))) press(position(event));
  });
  // also outside the canvas
  window.addEventListener("mousemove", (event) => {
    if (held !== null) pull(position(event));
  });
  window.addEventListener("mouseup", (event) => {
    if (event.button !== 0 || held === null) return;
    const { from, dragged } = held;
    held = null;
    if (!dragged) press(from);
  });
  canvas.addEventListener("wheel", (event) => {
    const lines = event.deltaMode === 0 ? 1 : 30;
    // a touchpad says with ctrlKey that two fingers move apart
    const factor = Math.exp(-event.deltaY * lines * (event.ctrlKey ? 0.01 : 0.0015));
    if (!glide.zoom(position(event), factor)) return;
    event.preventDefault();
    moved();
  }, { passive: false });
  // The page scrolls instead where there is nothing to change. A finger that
  // stays makes the events of a mouse later.
  const two = ({ touches }) => {
    const [first, second] = [...touches].map(position);
    return { apart: distance(first, second), middle: [(first[0] + second[0]) / 2, (first[1] + second[1]) / 2] };
  };
  canvas.addEventListener("touchstart", (event) => {
    pinch = null;
    if (event.touches.length === 1) hold(position(event.touches[0]));
    else if (event.touches.length === 2) {
      held = null;
      pinch = two(event);
      if (viewsAt(ctx, pinch.middle).length === 0) pinch = null;
      else {
        glide.stop();
        event.preventDefault();
      }
    }
  }, { passive: false });
  canvas.addEventListener("touchmove", (event) => {
    if (pinch !== null && event.touches.length === 2) {
      event.preventDefault();
      const next = two(event);
      const larger = zoomAt(ctx, pinch.middle, next.apart / Math.max(1, pinch.apart));
      const view = grab(ctx, pinch.middle);
      const along = view !== null && drag(view, [0, 1].map((a) => next.middle[a] - pinch.middle[a]));
      pinch = next;
      if (larger || along) moved();
    } else if (held !== null) {
      event.preventDefault();
      pull(position(event.touches[0]));
    }
  }, { passive: false });
  const end = (event) => {
    if (pinch !== null || held?.dragged) event.preventDefault();
    pinch = null;
    held = null;
  };
  canvas.addEventListener("touchend", end, { passive: false });
  canvas.addEventListener("touchcancel", end, { passive: false });
}

// Shows the game of state on canvas and applies the clicks on it. Options
// are theme, sizes and colors replacing those of defaultTheme, and actions,
// which shows the list of legal actions beside the game. The A key shows or
// hides it. viewer is the player who looks, as in Context, and assets the URL
// of the directory of the pictures. players gives seats to programs, as in
// { 1: "rl:choose", 2: (state, legal) => legal[0] }, and delay is how long they and chance
// wait before a move, in milliseconds, with random in place of Math.random.
// With chance false, its outcomes are chosen with the mouse, and with
// animations false nothing of an Animation is shown, and nothing glides.
// Returns the context, whose redraw method draws the game again after it
// changed from outside, and whose showActions method shows or hides the list.
export function run(build, state, canvas, options = {}) {
  const root = new build();
  const ctx = new Context({ ...defaultTheme, ...(build.theme ?? {}), ...(options.theme ?? {}) }, canvas, state,
    options.viewer ?? null, new Pictures(options.assets));
  let actions = options.actions ?? false;
  let listed = null;
  const shown = () => {
    if (!actions) return root;
    listed ??= new WithActionList(root, state);
    return listed;
  };
  if (options.animations ?? true) animate(ctx, state);
  else ctx.clock.moving = false;
  let pointer = null;
  let drawn = [1, 1];
  const glide = new SmoothZoom(ctx);
  // the next frame of the animations, while one plays
  let next = null;
  const render = () => {
    const [w, h] = canvasSize(shown(), state.game, ctx);
    // as many pixels as the screen has, also where a page shows more than
    // one for each of CSS
    const ratio = window.devicePixelRatio || 1;
    const [across, down] = [Math.round(w * ratio), Math.round(h * ratio)];
    if (canvas.width !== across || canvas.height !== down) {
      canvas.width = across;
      canvas.height = down;
      canvas.style.width = `${w}px`;
    }
    drawn = [w, h];
    ctx.g.setTransform(across / w, 0, 0, down / h, 0, 0);
    draw(shown(), state.game, ctx, state);
    if (pointer) {
      hover(shown(), ctx, pointer);
      drawTooltips(ctx, pointer, drawn);
    }
    if (next === null && (glide.active || ctx.animations.some(({ playing }) => playing.length !== 0))) {
      next = requestAnimationFrame(() => {
        next = null;
        glide.step();
        render();
      });
    }
  };
  // Says what is under the mouse, and draws again when a tooltip is due.
  let due = null;
  const follow = () => {
    const { since } = ctx;
    lookAt(ctx, state, pointer);
    if (ctx.since === since) return;
    clearTimeout(due);
    due = setTimeout(render, ctx.tooltipDelay + 1);
  };
  const players = new Players(state, () => changed(), {
    seats: options.players, delay: options.delay, random: options.random, chance: options.chance,
  });
  const changed = () => {
    players.update();
    render();
    // the move can have put something else under the mouse
    if (pointer) {
      follow();
      render();
    }
  };
  ctx.pictures.changed = render;
  ctx.redraw = () => {
    state.version++;
    changed();
  };
  ctx.showActions = (show) => {
    actions = show;
    render();
  };
  window.addEventListener("keydown", (event) => {
    if (event.key === "a" || event.key === "A") ctx.showActions(!actions);
  });
  const position = (event) => {
    // the style of the page can show the canvas in another size
    const box = canvas.getBoundingClientRect();
    return [(event.clientX - box.left) * drawn[0] / box.width, (event.clientY - box.top) * drawn[1] / box.height];
  };
  canvas.addEventListener("contextmenu", (event) => event.preventDefault());
  listen(ctx, canvas, position, glide, (at, button) => {
    if (dispatch(ctx, state, at, button)) changed();
  }, render);
  canvas.addEventListener("mousemove", (event) => {
    pointer = position(event);
    follow();
    render();
  });
  canvas.addEventListener("mouseleave", () => {
    pointer = null;
    ctx.pointed = null;
    clearTimeout(due);
    render();
  });
  changed();
  return ctx;
}
