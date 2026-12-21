# REQUIRES: has_wasm, has_playwright
# RUN: split-file %s %t
# RUN: %wasm_build %t/source.rl %t/out
# RUN: cp %t/index.html %t/out/index.html
# RUN: node %t/serve.cjs %t/out | FileCheck %s

# The wrapper runs in a web page in headless Chromium: the page loads the
# emscripten module and the wrapper as ES modules and plays a game.

# CHECK: page: start 0
# CHECK: page: moved 3 true
# CHECK: page: precondition PreconditionError
# CHECK: page: label hello world
# CHECK: page: done

#--- source.rl
import string

act game() -> Game:
    frm total = 0
    while true:
        act add(Int amount) { amount > 0 }
            total = total + amount

fun label(String name) -> String:
    let result = s("hello ")
    result.append(name)
    return result

#--- index.html
<!DOCTYPE html>
<html>
<body>
<script type="module">
import createModule from "./module.mjs";
import * as rl from "./game.js";

await rl.load(createModule);
const game = rl.game();
console.log("start", game.total);
game.add(1);
game.add(2);
console.log("moved", game.total, game.can_add(1));
try { game.add(0); } catch (e) { console.log("precondition", e.constructor.name); }
console.log("label", rl.label("world"));
game.dispose();
console.log("done");
</script>
</body>
</html>

#--- serve.cjs
// serves a directory over http, since browsers do not load modules from
// files, and prints what the page logs
const http = require("http");
const fs = require("fs");
const path = require("path");
const { chromium } = require("playwright");

const root = process.argv[2];
const types = { ".html": "text/html", ".js": "text/javascript", ".mjs": "text/javascript", ".wasm": "application/wasm" };
const server = http.createServer((request, response) => {
  const file = path.join(root, decodeURIComponent(new URL(request.url, "http://x").pathname));
  fs.readFile(file, (error, data) => {
    if (error) {
      response.writeHead(404);
      response.end();
      return;
    }
    response.writeHead(200, { "Content-Type": types[path.extname(file)] || "application/octet-stream" });
    response.end(data);
  });
});

server.listen(0, "127.0.0.1", async () => {
  const browser = await chromium.launch();
  try {
    const page = await browser.newPage();
    const finished = new Promise((resolve) => {
      page.on("console", (message) => {
        console.log(`page: ${message.text()}`);
        if (message.text() === "done") resolve();
      });
      page.on("pageerror", (error) => {
        console.log(`page error: ${error.message}`);
        resolve();
      });
    });
    await page.goto(`http://127.0.0.1:${server.address().port}/index.html`);
    await Promise.race([finished, new Promise((resolve) => setTimeout(resolve, 30000))]);
  } finally {
    await browser.close();
    server.close();
  }
});
