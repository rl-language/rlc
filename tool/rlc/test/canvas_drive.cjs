// Runs the canvas interface of a game in headless Chromium and clicks it
// with the mouse, for the tests of stdlib/ui/interface.rl.
//
//   canvas_drive.cjs OUTDIR UI.mjs BASE.mjs [options...] [steps...]
//
// OUTDIR holds the game built by wasm_build.py, UI.mjs the generated
// interface and BASE.mjs stdlib/ui/canvas/base.mjs. The page shows the game
// started by play. The options are
//
//   --actions      shows the list of legal actions beside the game
//   --no-chance    leaves the turns of chance to the steps
//   --viewer V     shows what the player V, or all, may see
//   --assets DIR   serves the pictures in DIR, which are missing otherwise
//   --program N    gives the seat N to a program playing its last legal
//                  action, or N=WHO to random or rl:FUNCTION
//
// The driver waits for chance and the program before each step, and prints the clickable widgets of the first frame, then
// runs the steps in order:
//
//   --click T,B    clicks target T of the last frame with button B (1 or 3),
//                  where T is a number, or the name of the class of the
//                  widget followed by :K for its K-th widget, from 0
//   --hover T      moves the mouse over target T, a number
//   --rest         waits until the Tooltips of what is under the mouse are due
//   --random N     makes N clicks chosen among the legal ones with a fixed
//                  seed, each of which must change the game
//   --refused      clicks a target where no click with that button is legal,
//                  which must not change the game
//   --print EXPR   prints EXPR, evaluated in the page, where ui.game is the
//                  game, ui.state what the widgets see of it and ui.rl the
//                  wrapper
//   --pixel X,Y    prints the red, green and blue of a pixel of the canvas
//   --screenshot F saves a picture of the page
//
// It ends by printing the number of errors in the page.
const http = require("http");
const fs = require("fs");
const path = require("path");
const { chromium } = require("playwright");

const [root, uiModule, baseModule, ...rest] = process.argv.slice(2);
const options = {};
let steps = rest;
while (["--actions", "--no-chance", "--viewer", "--assets", "--program"].includes(steps[0])) {
  const flag = steps[0] === "--actions" || steps[0] === "--no-chance";
  options[steps[0].slice(2)] = flag ? true : steps[1];
  steps = steps.slice(flag ? 1 : 2);
}
const viewer = options.viewer === undefined || options.viewer === "all" ? options.viewer : Number(options.viewer);

let players = "{}";
if (options.program !== undefined) {
  const [seat, who] = options.program.split("=");
  players = `{ ${Number(seat)}: ${who ? JSON.stringify(who) : "(state, legal) => legal[legal.length - 1]"} }`;
}

const page_html = `<!DOCTYPE html>
<html>
<body style="margin: 8px">
<canvas id="ui"></canvas>
<script type="module">
import createModule from "./module.mjs";
import * as rl from "./game.js";
import { build } from "./ui.mjs";
import { run, gameState, placeOf, prepare } from "./base.mjs";

await rl.load(createModule);
const state = gameState(rl, rl.play());
const ctx = run(build, state, document.getElementById("ui"), {
  actions: ${options.actions === true},
  chance: ${options["no-chance"] !== true},
  viewer: ${JSON.stringify(viewer ?? null)},
  assets: "assets",
  players: ${players},
  delay: 1,
  random: () => 0.5,
});
window.ui = {
  ctx,
  rl,
  state,
  game: state.game,
  targets: () => ctx.targets.map((node) => ({
    name: node.constructor.name,
    rect: placeOf(node),
    buttons: node.buttons,
    legal: node.buttons.filter((button) => button !== 0 && prepare(state, node, button) !== null),
  })),
  // what a click can change: the game, the selection and the clicks legal
  // next. to_string of the game, which a program built with stdlib/learn.rl
  // has, also writes what the game holds on the heap.
  snapshot: () => {
    let text = state.game.toString();
    try {
      text = String(rl.to_string(state.game));
    } catch (error) {}
    // with a program, a turn can lead back to the same game
    const moves = ${options.program === undefined ? 0 : "state.version"};
    return JSON.stringify([window.ui.targets(), state.selection, moves]) + text;
  },
};
window.ready = true;
</script>
</body>
</html>
`;

const files = { "/index.html": page_html, "/ui.mjs": fs.readFileSync(uiModule), "/base.mjs": fs.readFileSync(baseModule) };
const types = { ".html": "text/html", ".js": "text/javascript", ".mjs": "text/javascript", ".wasm": "application/wasm", ".png": "image/png" };
const server = http.createServer((request, response) => {
  const name = decodeURIComponent(new URL(request.url, "http://x").pathname);
  const send = (data) => {
    response.writeHead(200, { "Content-Type": types[path.extname(name)] || "application/octet-stream" });
    response.end(data);
  };
  if (name in files) return send(files[name]);
  const asset = name.startsWith("/assets/") && options.assets !== undefined;
  const file = asset ? path.join(options.assets, name.slice("/assets/".length)) : path.join(root, name);
  fs.readFile(file, (error, data) => {
    if (error) {
      response.writeHead(404);
      return response.end();
    }
    send(data);
  });
});

let seed = 12345;
function random() {
  seed = (seed * 1103515245 + 12345) % 2147483648;
  return seed / 2147483648;
}

server.listen(0, "127.0.0.1", async () => {
  const browser = await chromium.launch();
  let errors = 0;
  let failed = false;
  const fail = (message) => {
    console.log(`FAIL: ${message}`);
    failed = true;
  };
  try {
    const page = await browser.newPage({ viewport: { width: 1200, height: 900 } });
    page.on("pageerror", (error) => {
      errors++;
      console.log(`page error: ${error.message}`);
    });
    await page.goto(`http://127.0.0.1:${server.address().port}/index.html`);
    await page.waitForFunction(() => window.ready === true, null, { timeout: 60000 });
    // chance and the program have played, and the pictures are there or not
    const settled = () => page.waitForFunction(() => !window.ui.state.busy
      && [...window.ui.ctx.pictures.loaded.values()].every(({ status }) => status !== "loading"));
    await settled();
    const box = await page.locator("#ui").boundingBox();
    const targets = () => page.evaluate(() => window.ui.targets());
    const snapshot = () => page.evaluate(() => window.ui.snapshot());
    const click = async (target, button) => {
      const { x, y, w, h } = target.rect;
      // the canvas grows with the list of actions: keep it on the page
      const size = page.viewportSize();
      const width = Math.ceil(box.x + x + w + 16);
      const height = Math.ceil(box.y + y + h + 16);
      if (width > size.width || height > size.height)
        await page.setViewportSize({ width: Math.max(width, size.width), height: Math.max(height, size.height) });
      await page.mouse.click(box.x + x + w / 2, box.y + y + h / 2, { button: button === 3 ? "right" : "left" });
    };

    const first = await targets();
    const names = {};
    for (const target of first) names[target.name] = (names[target.name] || 0) + 1;
    console.log(`targets ${first.length}`);
    for (const name of Object.keys(names).sort()) console.log(`  ${name} ${names[name]}`);
    console.log(`legal ${first.reduce((sum, target) => sum + target.legal.length, 0)}`);

    for (let i = 0; i < steps.length; i++) {
      const step = steps[i];
      await settled();
      if (step === "--click") {
        const [which, button] = steps[++i].split(",");
        const all = await targets();
        let index = Number(which);
        if (Number.isNaN(index)) {
          const [name, k] = which.split(":");
          const found = all.map((target, i) => [target, i]).filter(([target]) => target.name === name);
          index = found[Number(k ?? 0)]?.[1];
          if (index === undefined) {
            fail(`no widget ${which}`);
            continue;
          }
        }
        const target = all[index];
        const before = await snapshot();
        await click(target, Number(button));
        const changed = before !== (await snapshot());
        console.log(`click ${target.name} ${index} ${button}: ${changed ? "changed" : "unchanged"}`);
      } else if (step === "--hover") {
        const { x, y, w, h } = (await targets())[Number(steps[++i])].rect;
        await page.mouse.move(box.x + x + w / 2, box.y + y + h / 2);
      } else if (step === "--wheel") {
        // up to come closer
        const [x, y, up] = steps[++i].split(",").map(Number);
        await page.mouse.move(box.x + x, box.y + y);
        await page.mouse.wheel(0, -up);
        // it gets there over some frames
        await page.waitForTimeout(700);
      } else if (step === "--drag") {
        const [x, y, right, down] = steps[++i].split(",").map(Number);
        await page.mouse.move(box.x + x, box.y + y);
        await page.mouse.down();
        await page.mouse.move(box.x + x + right, box.y + y + down, { steps: 4 });
        await page.mouse.up();
      } else if (step === "--rest") {
        await page.waitForTimeout(2 * (await page.evaluate(() => ui.ctx.tooltipDelay)));
      } else if (step === "--random") {
        const count = Number(steps[++i]);
        let made = 0;
        for (; made < count; made++) {
          const legal = [];
          for (const target of await targets()) for (const button of target.legal) legal.push([target, button]);
          if (legal.length === 0) break;
          const [target, button] = legal[Math.floor(random() * legal.length)];
          const before = await snapshot();
          await click(target, button);
          await settled();
          if (before === (await snapshot())) fail(`a legal click on ${target.name} with ${button} did nothing`);
        }
        console.log(`random clicks ${made}`);
      } else if (step === "--refused") {
        // a click that is not legal, where no legal click lies underneath
        const all = await targets();
        const center = (r) => [r.x + r.w / 2, r.y + r.h / 2];
        const covers = (r, [x, y]) => x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
        const refused = [];
        for (const target of all)
          for (const button of target.buttons)
            if (!all.some((other) => other.legal.includes(button) && covers(other.rect, center(target.rect))))
              refused.push([target, button]);
        if (refused.length === 0) {
          console.log("refused none");
          continue;
        }
        const [target, button] = refused[0];
        const before = await snapshot();
        await click(target, button);
        if (before !== (await snapshot())) fail(`an illegal click on ${target.name} with ${button} changed the game`);
        console.log(`refused ${target.name} ${button}`);
      } else if (step === "--print") {
        const expression = steps[++i];
        console.log(`${expression} = ${await page.evaluate(`String(${expression})`)}`);
      } else if (step === "--pixel") {
        const position = steps[++i].split(",").map(Number);
        const color = await page.evaluate(([x, y]) => [...window.ui.ctx.g.getImageData(x, y, 1, 1).data].slice(0, 3), position);
        console.log(`pixel ${position} is ${color}`);
      } else if (step === "--screenshot") {
        await page.screenshot({ path: steps[++i] });
      } else {
        fail(`unknown step ${step}`);
      }
    }
  } catch (error) {
    fail(error.message);
  } finally {
    console.log(`page errors ${errors}`);
    await browser.close();
    server.close();
    process.exitCode = failed || errors ? 1 : 0;
  }
});
