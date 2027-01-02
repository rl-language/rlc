# Build and test RLC from source

To run Rulebook programs with a packaged compiler, follow the [installation guide](tutorial.md#installation). Use a source build to work on the compiler, runtime or standard library.

## Prepare the workspace

These instructions use Bash on Linux or macOS. Install Git, Python 3 with virtual environment support, CMake, Ninja, Clang and Clang++. The default Linux build also uses LLD. On macOS, install the Xcode command line tools for the system SDK.

Run the commands below from the **parent** of the checkout. The build script expects the checkout to be named `rlc` and creates sibling directories for LLVM and RLC. If you already have this layout, skip the clone and update the submodules with `git -C rlc submodule update --init --recursive`.

```bash
mkdir rlc-infrastructure
cd rlc-infrastructure
git clone --recurse-submodules https://github.com/rl-language/rlc.git rlc
python3 -m venv .venv
source rlc/environment.sh
python -m pip install -r rlc/requirements.txt
```

In each new shell, return to `rlc-infrastructure` and run `source rlc/environment.sh`. This activates the virtual environment and adds the local LLVM tools and libraries to the search paths.

## Build the compiler

The first build downloads and builds LLVM if a suitable installation is missing. To inspect the commands first, append `--dry-run`. For a release build on Linux, run

```bash
python rlc/build.py --no-debug-llvm --no-debug-rlc
```

On macOS, add `--no-use-lld`. The script configures, builds, tests and installs RLC. The installed compiler is `rlc-release/install/bin/rlc`.

On macOS, LLVM and RLC are built to run on macOS 11 and later. An LLVM that was built before, or that is passed with `--llvm-dir`, keeps its own minimum version. To build it again, delete `llvm-release`, `llvm-install-release` and `rlc-release`.

On Windows, use `--no-debug-llvm --no-debug-rlc` in a Visual Studio developer shell. LLVM and RLC include the C and C++ runtimes, so the programs run without the Visual C++ redistributable. An LLVM that was built before keeps the runtime it was built with. To build it again, delete `llvm-release`, `llvm-install-release` and `rlc-release`.

- Omit `--no-debug-rlc` to also build `rlc-debug`. Keep `--no-debug-llvm` to use release LLVM for both compilers.
- Omit both flags to build debug and release versions of LLVM and RLC.
- Pass `--llvm-dir /path/to/llvm-install` to reuse a compatible LLVM installation containing Clang and MLIR. See `python rlc/build.py --help` for linkage and compiler options.
- Pass `--no-wasm-lsp` to skip the [language server for web pages](#build-the-language-server-for-web-pages), with the emscripten and the parts of LLVM that only it needs.

### Build for Windows from Linux

After a release build on Linux, install Wine and run

```bash
python rlc/crossbuild.py
```

It builds, for Windows on x64, the parts of LLVM that RLC uses in `llvm-windows` and the compiler in `rlc-windows/install`. The headers and libraries of Windows are downloaded in `windows-sdk` from Microsoft, whose [license](https://visualstudio.microsoft.com/license-terms/) applies to them. `--dry-run` prints the commands, and `--llvm-dir` selects an LLVM other than that of `build.py`.

To make the pip package for Windows, in `rlc-windows/dist`, run

```bash
ninja -C rlc-windows pip_package
```

## Rebuild and run tests

After editing sources, reuse the configured build directory. Replace `rlc-release` with `rlc-debug` throughout for a debug build.

```bash
ninja -C rlc-release
ctest --test-dir rlc-release --output-on-failure
ninja -C rlc-release install
```

To run just the compiler tests, use Lit. The second command selects tests by name. The third runs the interpreter configuration.

```bash
lit -sv rlc-release/tool/rlc/test
lit -sv rlc-release/tool/rlc/test --filter tic_tac_toe
lit -sv -Dinterpret=1 rlc-release/tool/rlc/test
```

### Test the language server

`rlc-lsp --annotated` opens a program and answers the requests written in its
comments. A caret points at the line above, and the word after it is the name of
a request of the protocol, without `textDocument/`.

```rlc
cls Circle:
    Int radius

fun main() -> Int:
    let c : Circle
    #       ^ definition
    # CHECK: `cls Circle:`
    #   ^ hover
    # CHECK: c: Circle
    return 0
```

It prints the errors of the program, then each request and its answer:

```text
diagnostics
5:13 definition
  1:1 `cls Circle:`
5:9 hover
  c: Circle
```

Write `name=value` after a request for the parameters it needs besides the
position, as in `^ rename newName=Disk`. The comments that follow a request are
not part of the program. The tests are in `tool/rlc/test/lsp`.

### Fuzz the language server

`rlc-fuzz-lsp` edits programs the way someone who is writing them does, and after
each edit sends every request at 24 of the words, or at all of them with
`--every-word`. It stops when the server crashes,
hangs, or parses a program into something invalid.

```bash
mkdir found
rlc-release/tool/rlc-fuzz-lsp/rlc-fuzz-lsp --stdlib=rlc/stdlib -max_total_time=60 found rlc/tool/rlc/test/lsp
```

The programs in the last directory are the ones it starts from, and it only
writes in the first one. The program that fails is written in the current
directory, as `crash-...` or `timeout-...`. Give it back to the tool to open it again.
`--verbose` prints the requests, and the last one is the one that failed:

```bash
rlc-release/tool/rlc-fuzz-lsp/rlc-fuzz-lsp --stdlib=rlc/stdlib --verbose crash-95da1d
```

To make it shorter, still failing:

```bash
rlc-release/tool/rlc-fuzz-lsp/rlc-fuzz-lsp --stdlib=rlc/stdlib --every-word -minimize_crash=1 -max_total_time=60 crash-95da1d
```

The other options are the ones of [libFuzzer](https://llvm.org/docs/LibFuzzer.html).
Use `-seed=` to repeat a run.

It finds more when the compiler is built to tell it which edits reach new code,
and to check memory. Use another build directory for that, with
`-DCMAKE_CXX_FLAGS="-O1 -g -fsanitize=address,fuzzer-no-link"` and
`-DCMAKE_BUILD_TYPE=None`, which keeps the assertions.

## Build the language server for web pages

`build.py` also compiles `rlc-lsp` to WebAssembly, so that an editor in a web page can use it without a server. The result is `rlc-lsp.js` and `rlc-lsp.wasm` in `rlc-wasm/install/lib/rlc/wasm`. The standard library is embedded in them.

It uses the `emcmake` in `PATH`, or else installs emscripten in `emsdk`. LLVM must be compiled to WebAssembly too, but only about 500 files of it, since the language server has no code generators. They are built in `llvm-wasm` and the language server in `rlc-wasm`. With `--llvm-dir`, the sources of LLVM are downloaded for this.

After editing sources, rebuild and test it with

```bash
ninja -C rlc-release install
ninja -C rlc-wasm install test
```

To configure it by hand, run `emcmake cmake` with `-DRLC_WASM_LSP=ON`, `LLVM_DIR` and `MLIR_DIR` in `llvm-wasm`, and `-DRLC_TBLGEN_EXE` set to the `rlc-tblgen` of a normal build.

`rlcLsp` creates a server. Each message of the protocol is a string with a JSON object, without the header that precedes it on standard input.

```js
const lsp = await rlcLsp({ onMessage: (text) => console.log(JSON.parse(text)) });
lsp.FS.mkdirTree('/project');
lsp.FS.writeFile('/project/pieces.rl', source);
lsp.addInclude('/project');
lsp.send(JSON.stringify({ jsonrpc: '2.0', id: 0, method: 'initialize', params: { capabilities: {} } }));
```

`send` returns after the answers have been given to `onMessage`, so run it in a worker to keep the page responsive. Documents opened with `textDocument/didOpen` need no file. Files that they import do, and are written with `FS`. `tool/rlc-lsp-wasm/test/protocol.cjs` is a complete example.

## Run the compiler

Save the [first example](language-reference.md#rlc) as `example.rl` in the workspace. The installed compiler locates its own runtime and standard library.

```bash
rlc-release/install/bin/rlc example.rl -o example
./example
```

For the Linux build tree, point the compiler at the source modules and runtime archive explicitly.

```bash
rlc-release/tool/rlc/rlc example.rl -i rlc/stdlib --runtime-lib rlc-release/lib/runtime/libruntime.a -o example
```

## Package for Python

```bash
ninja -C rlc-release pip_package
ls rlc-release/dist
```

Install the wheel for your Python version and platform using `python -m pip install` followed by its path.

The [language server for web pages](#build-the-language-server-for-web-pages) has a package of its own, `rl_language_lsp_wasm`. It has the version of the compiler, and one wheel works on every system.

```bash
ninja -C rlc-wasm pip_package
ls rlc-wasm/dist
```

`rl_language_lsp_wasm.DIRECTORY` is the directory of `rlc-lsp.js` and `rlc-lsp.wasm` once it is installed.

## Running benchmarks

Use `rlc-release/install/bin/rlc example.rl --timing -o example` to measure compilation. To measure the execution speed of compiled code, run `rlc-release/lib/utils/benchmark/ConnectFourBenchmark`. Other benchmark executables live in the same directory.

## Preview the documentation

Install Graphviz and a TeX distribution with TikZ and PDF conversion tools for diagrams. Install the documentation dependencies in the active environment and build with warnings treated as errors.

```bash
python -m pip install sphinx myst-parser sphinx-rtd-theme sphinxcontrib-tikz
python -m sphinx -W -b html rlc/docs/sphinx_doc docs-html
```

Open `docs-html/index.html`.

## Document the standard library

The pages under `rlc/docs/sphinx_doc/stdlib` are written by `rlc-doc` from the comments of the modules in `rlc/stdlib`. Edit the comments instead of the pages, then update them.

```bash
ninja -C rlc-release update_stdlibdoc
```

The `stdlibdoc_is_up_to_date` test fails when a page differs from its module. The `index.rst` files are written by hand.

`rlc-doc` reads comments as follows.

- The comment above a declaration describes it. Use backticks for code, and indent examples by four more spaces. The page writes **Example:** above them.
- The first comment of a file describes the module if an empty line or an import follows it. License headers are left out.
- `# ---- colors` starts a section of the page. A comment right below it introduces the section.
- Names that start with an underscore are private and are left out, and so is a field named `unused`.
- A function without a comment whose body is only `return` is left out. It gives a trait to a type, and the page lists the traits of each type.
- Functions without a comment are shown together. A function without a comment that follows one with the same name shares its description.
- Functions that follow each other and have the same comment, as operators do, are shown once with it.
- Functions whose first parameter is a type of the module are shown with that type.
- The first sentence about a module is its description in the list of the modules.

The pages of a library, which `--library` writes, link the names of types and modules. The lists of the types that satisfy each trait come from the type checker. A module that uses declarations of the program it is compiled with cannot be type checked and must be given to `--entry-module` in `CMakeLists.txt`.

The pages are plain Markdown. `_ext/stdlib_pages.py` and `_static/custom.css` choose how the site shows them.

List the public declarations of a module that have no comment with `--undocumented`. The tool also works on your own programs.

```bash
rlc-release/tool/rlc-doc/rlc-doc --undocumented rlc/stdlib/rng.rl
rlc-release/tool/rlc-doc/rlc-doc game.rl -o game.md
```
