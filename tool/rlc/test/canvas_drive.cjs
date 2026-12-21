// Runs the canvas interface of a game in headless Chromium and clicks it
// with the mouse, for the tests of stdlib/ui/javascript_classes.rl.
//
//   canvas_drive.cjs OUTDIR UI.mjs BASE.mjs [steps...]
//
// OUTDIR holds the game built by wasm_build.py, UI.mjs the generated
// interface and BASE.mjs stdlib/ui/canvas/base.mjs. The page shows the game
// started by play. The driver prints the clickable widgets of the first
// frame, then runs the steps in order:
//
//   --click T,B    clicks target T of the last frame with button B (1 or 3)
//   --random N     makes N clicks chosen among the legal ones with a fixed
//                  seed, each of which must change the game
//   --refused      clicks a target where no click with that button is legal,
//                  which must not change the game
//   --print EXPR   prints EXPR, evaluated in the page, where ui.game is the
//                  game and ui.rl the wrapper
//   --screenshot F saves a picture of the page
//
// It ends by printing the number of errors in the page.
const http = require("http");
const fs = require("fs");
const path = require("path");
const { chromium } = require("playwright");

const [root, uiModule, baseModule, ...steps] = process.argv.slice(2);

const page_html = `<!DOCTYPE html>
<html>
<body style="margin: 8px">
<canvas id="ui"></canvas>
<script type="module">
import createModule from "./module.mjs";
import * as rl from "./game.js";
import { build } from "./ui.mjs";
import { run, gameState, prepare } from "./base.mjs";

await rl.load(createModule);
const state = gameState(rl, rl.play());
const ctx = run(build, state, document.getElementById("ui"));
window.ui = {
  rl,
  game: state.game,
  targets: () => ctx.targets.map((node) => ({
    name: node.constructor.name,
    rect: node.rect,
    buttons: node.buttons,
    legal: node.buttons.filter((button) => prepare(state, node, button) !== null),
  })),
  // what a click can change: the game and the clicks legal next
  snapshot: () => JSON.stringify(window.ui.targets()) + state.game.toString(),
};
window.ready = true;
</script>
</body>
</html>
`;

const files = { "/index.html": page_html, "/ui.mjs": fs.readFileSync(uiModule), "/base.mjs": fs.readFileSync(baseModule) };
const types = { ".html": "text/html", ".js": "text/javascript", ".mjs": "text/javascript", ".wasm": "application/wasm" };
const server = http.createServer((request, response) => {
  const name = decodeURIComponent(new URL(request.url, "http://x").pathname);
  const send = (data) => {
    response.writeHead(200, { "Content-Type": types[path.extname(name)] || "application/octet-stream" });
    response.end(data);
  };
  if (name in files) return send(files[name]);
  fs.readFile(path.join(root, name), (error, data) => {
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
    const box = await page.locator("#ui").boundingBox();
    const targets = () => page.evaluate(() => window.ui.targets());
    const snapshot = () => page.evaluate(() => window.ui.snapshot());
    const click = async (target, button) => {
      const { x, y, w, h } = target.rect;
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
      if (step === "--click") {
        const [index, button] = steps[++i].split(",").map(Number);
        const target = (await targets())[index];
        const before = await snapshot();
        await click(target, button);
        const changed = before !== (await snapshot());
        console.log(`click ${target.name} ${index} ${button}: ${changed ? "changed" : "unchanged"}`);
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
