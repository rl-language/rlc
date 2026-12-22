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

- Omit `--no-debug-rlc` to also build `rlc-debug`. Keep `--no-debug-llvm` to use release LLVM for both compilers.
- Omit both flags to build debug and release versions of LLVM and RLC.
- Pass `--llvm-dir /path/to/llvm-install` to reuse a compatible LLVM installation containing Clang and MLIR. See `python rlc/build.py --help` for linkage and compiler options.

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

## Running benchmarks

Use `rlc-release/install/bin/rlc example.rl --timing -o example` to measure compilation. To measure the execution speed of compiled code, run `rlc-release/lib/utils/benchmark/ConnectFourBenchmark`. Other benchmark executables live in the same directory.

## Preview the documentation

Install Graphviz and a TeX distribution with TikZ and PDF conversion tools for diagrams. Install the documentation dependencies in the active environment and build with warnings treated as errors.

```bash
python -m pip install sphinx myst-parser sphinx-rtd-theme sphinxcontrib-tikz
python -m sphinx -W -b html rlc/docs/sphinx_doc docs-html
```

Open `docs-html/index.html`. The `stdlibdoc` Ninja target writes generated API pages to `rlc-release/stdlib`. Review changes there before updating the checked-in pages under `rlc/docs/sphinx_doc/stdlib`.
