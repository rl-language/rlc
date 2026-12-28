import glob
import importlib.util
import os
import sys

import lit.util
import shutil
import subprocess

from lit.llvm import llvm_config
from lit.llvm.subst import ToolSubst
from lit.llvm.subst import FindTool

config.name = "RLC"

config.suffixes = [
    ".rl",
    ".ll",
]

config.test_format = lit.formats.ShTest(execute_external=False)
config.test_source_root = os.path.dirname(__file__)
config.test_exec_root = os.path.join(config.rlc_obj_root, "test")
lit.util.usePlatformSdkOnDarwin(config, lit_config)
config.substitutions.append(("%PATH%", config.environment["PATH"]))

# lit runs a test on each core. Torch would use all of them in each test that
# trains, and its threads wait for each other in busy loops, so that training
# for seconds takes minutes when other tests run.
config.environment["OMP_NUM_THREADS"] = "1"
config.substitutions.append(("%shlibext", config.llvm_shlib_ext))
config.substitutions.append(("%stdlib", config.rlc_stdlib))
config.substitutions.append(("%pyscript", config.python_scripts))
config.substitutions.append(("%fuzzer_lib", config.rlc_fuzzer_lib))
config.substitutions.append(("%runtime_lib", config.rlc_runtime_lib))
config.substitutions.append(("%pyrlc_lib", config.rlc_pyrlc_lib))
config.substitutions.append(("%exeext", config.llvm_exe_ext))
config.substitutions.append(("%libext", config.llvm_lib_ext))
config.substitutions.append(("%sharedext", config.llvm_shared_ext))
llvm_config.with_system_environment(
    ["HOME", "INCLUDE", "LIB", "TMP", "TEMP"], append_path=True
)
llvm_config.use_default_substitutions()

config.excludes = ["CMakeLists.txt", "lit.cfg.py", "lit.site.cfg.py", "interpret_wrapper.py", "wasm_build.py", "wasm_layout_check.py", "wasm_corpus.py", "canvas_drive.cjs", "scene_targets.rl", "show_probe.rl", "cmake_package.py"]

llvm_config.with_environment("PATH", config.rlc_tool_dir, append_path=True)
llvm_config.with_environment("PATH", config.rlc_opt_tool_dir, append_path=True)
llvm_config.with_environment("PATH", config.llvm_tools_dir, append_path=True)

rlc_doc_tool_dir = os.path.join(config.rlc_tool_dir, "..", "rlc-doc")
rlc_lsp_tool_dir = os.path.join(config.rlc_tool_dir, "..", "rlc-lsp")
tool_dirs = [config.rlc_tool_dir, config.rlc_opt_tool_dir, rlc_doc_tool_dir, rlc_lsp_tool_dir, config.llvm_tools_dir]

# clang++ is found in PATH, replacing the clang in it breaks where programs
# have an extension
clang = ToolSubst("clang", post="-.+")
tools = [clang, "rlc", "rlc-opt", "rlc-doc", "rlc-lsp"]

# The JavaScript wrapper tests compile programs to WebAssembly with emscripten
# and run them with node. tsc checks the TypeScript declarations and compiles
# the tests written in TypeScript.
if shutil.which('emcc') and shutil.which('node'):
    config.available_features.add('has_wasm')
    wasm_build = os.path.join(os.path.dirname(__file__), "wasm_build.py")
    runtime_dir = os.path.join(os.path.dirname(__file__), "..", "..", "..", "lib", "runtime")
    config.substitutions.append(
        ("%wasm_build", f"{sys.executable} {wasm_build} --stdlib {config.rlc_stdlib} --runtime {os.path.abspath(runtime_dir)}")
    )
    config.substitutions.append(
        ("%wasm_layout_check", f"{sys.executable} {os.path.join(os.path.dirname(__file__), 'wasm_layout_check.py')}")
    )
    config.substitutions.append(
        ("%wasm_corpus", f"{sys.executable} {os.path.join(os.path.dirname(__file__), 'wasm_corpus.py')} --stdlib {config.rlc_stdlib} --runtime {os.path.abspath(runtime_dir)}")
    )
    # a browser for the tests that load the wrapper in a web page, where
    # node and playwright find their modules and browsers
    for name in ["NODE_PATH", "PLAYWRIGHT_BROWSERS_PATH"]:
        if name in os.environ:
            config.environment[name] = os.environ[name]
    probe = subprocess.run(["node", "-e", "require('playwright')"], capture_output=True)
    if probe.returncode == 0:
        config.available_features.add('has_playwright')
        config.substitutions.append(
            ("%canvas_drive", f"node {os.path.join(os.path.dirname(__file__), 'canvas_drive.cjs')}")
        )
if shutil.which('tsc'):
    config.available_features.add('has_tsc')
    config.substitutions.append(
        ("%tsc", "tsc --strict --target es2022 --module nodenext --moduleResolution nodenext --lib es2022,esnext.disposable,dom")
    )

if shutil.which('mcs') and shutil.which('mono'):
    config.available_features.add('has_mono')

# The tests of the CMake package build projects with it.
if shutil.which('cmake') and shutil.which('ctest') and shutil.which('ninja') and os.name != 'nt':
    config.available_features.add('has_cmake')
    script = os.path.join(os.path.dirname(__file__), "cmake_package.py")
    config.substitutions.append(
        ("%cmake_package", f"{sys.executable} {script} --config {config.rlc_obj_root} --stdlib {config.rlc_stdlib} --python {config.python_scripts} --library {config.rlc_runtime_lib} --library {config.rlc_fuzzer_lib} --library {config.rlc_pyrlc_lib}")
    )

if shutil.which('ruby'):
    config.available_features.add('has_ruby')

if importlib.util.find_spec('pygame') is not None:
    config.available_features.add('has_pygame')

# rlc-pygame --video writes with it
if shutil.which('ffmpeg') and shutil.which('ffprobe'):
    config.available_features.add('has_ffmpeg')

# With -Dinterpret=1 the programs built by the tests are run by the
# interpreter, rlc --interpret, instead of being compiled. Tests that the
# interpreter does not support yet are marked UNSUPPORTED: interpret.
if lit_config.params.get("interpret", "0") not in ("0", ""):
    config.available_features.add("interpret")
    # keep the files of the two modes apart, so that they can run at once
    config.test_exec_root = os.path.join(config.rlc_obj_root, "test-interpret")
    real_rlc = lit.util.which("rlc", config.rlc_tool_dir)
    wrapper = os.path.join(os.path.dirname(__file__), "interpret_wrapper.py")
    if os.name == "nt":
        # scripts receive the path of rlc as an argument, so it must be a program
        sys.path.insert(0, os.path.dirname(__file__))
        from interpret_wrapper import write_launcher

        os.makedirs(config.test_exec_root, exist_ok=True)
        launcher = os.path.join(config.test_exec_root, "interpret_wrapper.exe")
        write_launcher(launcher, [sys.executable, wrapper])
        wrapper = launcher
    config.environment["RLC_INTERPRET_COMPILER"] = real_rlc
    tools = [clang, ToolSubst("rlc", command=wrapper), "rlc-opt", "rlc-doc", "rlc-lsp"]

llvm_config.add_tool_substitutions(tools, tool_dirs)

# On windows the address sanitizer is a dll next to the other runtimes of clang
if os.name == "nt":
    for directory in glob.glob(os.path.join(config.llvm_tools_dir, "..", "lib", "clang", "*", "lib", "windows")):
        llvm_config.with_environment("PATH", os.path.normpath(directory), append_path=True)

# Set the LD_LIBRARY_PATH
ld_library_path = os.path.pathsep.join((config.environment.get("LD_LIBRARY_PATH", "")))

config.environment["LD_LIBRARY_PATH"] = ld_library_path
config.environment["RLC_PYTHON_LIB_PATH"] = config.rlc_pyrlc_lib
config.environment["RLC_RUNTIME_LIB_PATH"] = config.rlc_runtime_lib
