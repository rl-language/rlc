#
# Copyright 2024 Massimo Fioravanti
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#   http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
from functools import cached_property
from types import ModuleType
from shutil import which
from importlib import import_module, machinery, util
import os
import random
import sys
import inspect
from math import log2, ceil, floor
import pathlib
from pathlib import Path
from collections import defaultdict
from tempfile import mkdtemp
from subprocess import run
from ctypes import Structure, Array, memmove
from sys import stdout, stderr

from .game_types import GameTypes, game_types

loaded_libs = {}


def import_file(name, file_path):
    if name in loaded_libs:
        return loaded_libs[name]
    loader = machinery.SourceFileLoader(name, file_path)
    spec = util.spec_from_loader(name, loader)
    mod = util.module_from_spec(spec)
    loader.exec_module(mod)
    loaded_libs[name] = mod
    return mod


class _ActionTable:
    def __init__(self, vector):
        self.vector = vector
        self.actions = [vector.get(i).contents for i in range(vector.size())]


class State:
    def __init__(self, program):
        self.program = program
        self.state = self.program.types.start()
        # Counts the changes of the game, for those who keep what they
        # computed from it. Whoever changes state directly adds to it.
        self.version = 0
        # Called with each action that is about to be applied, while the game
        # is still as it was before, for those who show what happens.
        self.before_step = None

    @property
    def num_actions(self):
        return len(self.program.largest_policy_table.actions)

    @cached_property
    def valid_action_vector(self):
        return self.module.make_valid_actions_vector(
            self.program.largest_policy_table.vector, self.state
        )

    def update_valid_actions(self):
        # Only the active prefix is written. Fixed-width consumers clear padding.
        self.program.get_valid_actions(
            self.valid_action_vector, self.raw_actions, self.state
        )

    @property
    def _active_table(self):
        return self.program.policy_tables[
            self.program.resumption_group(self.state.resume_index)
        ]

    @property
    def raw_actions(self):
        return self._active_table.vector

    @property
    def actions(self):
        return self._active_table.actions

    @property
    def module(self):
        return self.program.module

    @property
    def legal_actions_indicies(self):
        actions = self.actions
        if not actions:
            return []
        self.update_valid_actions()
        mask = self.valid_action_vector.get(0)[:len(actions)]
        return [i for i, valid in enumerate(mask) if valid]

    @property
    def legal_actions(self):
        actions = self.actions
        return [actions[i] for i in self.legal_actions_indicies]

    def random_action(self, generator=random):
        """A legal action, picked by generator, or None when there is none. The
        actions are not listed where a validator has from_random, so each of
        those counts once, whatever number of values its arguments have."""
        size = 1024
        random_bytes = self.module.VectorTint8_tT()
        random_bytes.resize(size)
        memmove(random_bytes.get(0), generator.randbytes(size), size)
        chosen = self.program.types.AnyAction()
        if not self.module.random_action(self.state, self.program.random_actions,
                                         self.program.types.AnyValidators(),
                                         random_bytes, chosen):
            return None
        return chosen

    def reset(self, seed=None, options=None, path_to_binary_state=None):
        self.version += 1
        if path_to_binary_state == None:
            self.state = self.program.types.start()
        else:
            if not self.load_byte_vector_from_file(path_to_binary_state):
                raise ValueError(f"{path_to_binary_state} does not hold a state of this game")

    def step(self, action):
        """Applies action, or raises ValueError and leaves the game as it was
        when the action is not legal."""
        if not self.can_apply(action):
            raise ValueError(f"the action is not legal now: {action}")
        if self.before_step is not None:
            self.before_step(action)
        self.program.module.apply(action, self.state)
        self.version += 1

    def waits_for(self, name) -> bool:
        """Whether the action called name, as GameMove, is one of those the
        game waits for, which can still be illegal with every argument."""
        return self.program.waits_for(self.state.resume_index, name)

    def can_apply(self, action) -> bool:
        return self.program.module.can_apply(action, self.state)

    # What a state writes with as_byte_vector and write_binary is read by
    # load_byte_vector and load_byte_vector_from_file, and its str by
    # load_string and load_string_from_file. Those that load return whether
    # they could, and otherwise leave the game as it was.

    def _load(self, load, source) -> bool:
        loaded = self.program.types.start()
        if not load(source, loaded):
            return False
        self.state = loaded
        self.version += 1
        return True

    def as_byte_vector(self) -> bytes:
        return self.program.as_byte_vector(self.state)

    def load_byte_vector(self, byte_vector: bytes) -> bool:
        return self._load(self.program.load_byte_vector, byte_vector)

    def load_string(self, string: str) -> bool:
        return self._load(self.program.load_string, string)

    def write_binary(self, path: str):
        self.program.write_binary(path, self.state)

    def load_byte_vector_from_file(self, path: str) -> bool:
        return self._load(self.program.load_byte_vector_from_file, path)

    def load_string_from_file(self, path: str) -> bool:
        return self._load(self.program.load_string_from_file, path)

    def print(self):
        self.program.module.print(self.state)

    def is_done(self) -> bool:
        return self.state.resume_index == -1

    def __str__(self) -> str:
        return str(self.state)

    def pretty_print(self) -> str:
        return self.program.module.pretty_print(self.state)


class Program:
    def __init__(self, module_path: str, tmp_dir=None, action="play"):
        if not isinstance(module_path, ModuleType):
            self.module_path = module_path
            self.module = import_file(module_path, module_path)
        else:
            self.module = module_path
            self.module_path = None
        self.tmp_dir = tmp_dir
        self.action = action
        if action != "play":
            self.module._game_types = GameTypes(self.module, action)

    @property
    def types(self):
        """The classes of the game, whatever their names are."""
        return game_types(self.module)

    @cached_property
    def get_valid_actions(self):
        # by its mangled name, which is faster than choosing the overload
        name = self.types.name
        return self.types.function(
            f"rl_get_valid_actions__VectorTint8_tT_VectorTAny{name}ActionT_{name}")

    @cached_property
    def policy_tables(self):
        # Keep the owning vector alive for all environments sharing these views.
        self._policy_vectors = self.module.policy_action_tables(
            self.types.ResumptionAction(), self.types.AnyAction()
        )
        # One table for each distinct group. Completed frames have no moves.
        tables = {
            i: _ActionTable(self._policy_vectors.get(i).contents)
            for i in range(self._policy_vectors.size())
        }
        tables[-1] = _ActionTable(self.types.ActionVector())
        return tables

    @cached_property
    def byte_actions(self):
        """For each resumption group, the actions that cannot be listed and that a
        validator makes from bytes, with nothing in the arguments it makes."""
        self._byte_action_vectors = self.module.actions_made_of_bytes(
            self.types.ResumptionAction(), self.types.AnyAction(),
            self.types.start(), self.types.AnyValidators()
        )
        tables = {
            i: _ActionTable(self._byte_action_vectors.get(i).contents).actions
            for i in range(self._byte_action_vectors.size())
        }
        tables[-1] = []
        return tables

    @cached_property
    def random_actions(self):
        """What State.random_action keeps from one call to the next."""
        return self.types.RandomActions()

    def finds_every_action(self) -> bool:
        """Whether State.random_action can find every action. Prints which ones
        it cannot, and why."""
        return self.module.print_partial_enumeration_errors(
            self.types.AnyAction(), self.types.start(), self.types.AnyValidators())

    @cached_property
    def _resumption_groups(self):
        return self.types.ResumptionAction()

    def resumption_group(self, resume_index: int) -> int:
        return self.module.resumption_group(self._resumption_groups, resume_index)

    @cached_property
    def _action_names(self):
        """The names of the actions of each resumption group."""
        def alternatives(kind):
            # an alternative holds a union of its types
            return [field[1] for field in dict(kind._fields_)["_content"]._fields_]

        return [{action.__name__ for action in alternatives(group)}
                for group in alternatives(self.types.ResumptionAction)]

    def waits_for(self, resume_index: int, name: str) -> bool:
        """Whether a game suspended at resume_index waits for the action
        called name, among others."""
        group = self.resumption_group(resume_index)
        return group >= 0 and name in self._action_names[group]

    @cached_property
    def largest_policy_table(self):
        return max(self.policy_tables.values(), key=lambda table: len(table.actions))

    def start(self) -> State:
        return State(self)

    def parse_action(self, action: str):
        any_action = self.types.AnyAction()
        rl_string = self.to_rl_string(action)
        if self.module.from_string(any_action, rl_string):
            return any_action
        else:
            return None

    def parse_actions_from_binary_buffer(self, actions: bytes) -> [list]:
        vector = self._bytes_to_byte_vector(actions)
        any_action = self.types.AnyAction()
        vec = self.module.parse_actions(any_action, vector)
        to_return = []
        for i in range(getattr(vec, "_size")):
            to_return.append(getattr(vec, "_data")[i])
        return to_return

    def _bytes_to_byte_vector(self, byte_vector: bytes):
        vector = self.module.VectorTint8_tT()
        for byte in byte_vector:
            vector.append(byte)
        return vector

    @property
    def action_names(self) -> [str]:
        return [name for name in self.module.actions.keys()]

    def dump(self):
        for name in self.action_names:
            print(name)

    def to_rl_string(self, string):
        return self.module.rl_s__strlit_r_String(string)

    def __enter__(self):
        return self

    def cleanup(self):
        self.__exit__()

    def __exit__(self, *args):
        import ctypes
        import _ctypes

        libHandle = self.module.lib._handle

    def as_byte_vector(self, obj):
        result = self.module.as_byte_vector(obj)
        real_content = []
        for i in range(getattr(result, "_size")):
            real_content.append(getattr(result, "_data")[i] + 128)
        return bytes(real_content)

    def load_string(self, string: str, obj) -> bool:
        rl_string = self.to_rl_string(string)
        return self.module.from_string(obj, rl_string)

    def load_byte_vector(self, byte_vector, obj) -> bool:
        vector = self.module.VectorTint8_tT()
        for byte in byte_vector:
            vector.append(byte - 128)
        return self.module.from_byte_vector(obj, vector)

    def write_binary(self, path: str, obj):
        with open(path, mode="wb") as file:
            file.write(self.as_byte_vector(obj))
            file.flush()

    def load_byte_vector_from_file(self, path: str, obj) -> bool:
        with open(path, mode="rb") as file:
            return self.load_byte_vector(file.read(), obj)

    def load_string_from_file(self, path: str, obj) -> bool:
        with open(path, mode="r") as file:
            bytes = file.read()
            return self.load_string(bytes, obj)


def stdlib_location(rlc):
    rlc_path = which(rlc)
    assert (
        rlc_path is not None
    ), "could not find executable {}, use --rlc <path_to_rlc> to configure it".format(
        rlc
    )
    return pathlib.Path(rlc_path).parent.parent.absolute() / "lib" / "rlc" / "stdlib"


def stdlib_file(file, rlc="rlc", stdlib=None):
    if stdlib != None:
        return pathlib.Path(stdlib) / file
    return stdlib_location(rlc) / file


def _include_args(rlc_includes, stdlib):
    args = [flag for include in rlc_includes for flag in ("-i", include)]
    if stdlib is not None:
        args += ["-i", stdlib]
    return args


def _make_cl_args(
    output_dir,
    sources=[],
    rlc_compiler="rlc",
    rlc_includes=[],
    rlc_runtime_lib="",
    pyrlc_runtime_lib=None,
    optimized=True,
    gen_python_methods=True,
    stdlib=None,
    extra_rlc_args=[],
    action="play",
):
    s = [source for source in sources]
    if gen_python_methods:
        extra_rlc_args = [*extra_rlc_args, "--entry=learn", f"--action={action}"]

    include_args = _include_args(rlc_includes, stdlib)

    command_line_python = [
                rlc_compiler,
                *s,
                "--python",
                "-o",
                Path(output_dir) / Path("wrapper.py"),
                "-O2" if optimized else "",
            ] + include_args + extra_rlc_args
    lib_name = (
        "lib.dll"
        if os.name == "nt"
        else ("lib.dylib" if sys.platform == "darwin" else "lib.so")
    )
    args = [
        rlc_compiler,
        *s,
        "--shared",
        "--pylib",
        "-o",
        Path(output_dir) / Path(lib_name),
        "-O2" if optimized else "",
    ]
    if rlc_runtime_lib != "":
        args = args + ["--runtime-lib", rlc_runtime_lib]
    if pyrlc_runtime_lib != None:
        args = args + ["--pyrlc-lib", pyrlc_runtime_lib]
    args = args + include_args + extra_rlc_args
    return (command_line_python, args)

def compile(
    sources=[],
    rlc_compiler="rlc",
    rlc_includes=[],
    rlc_runtime_lib="",
    pyrlc_runtime_lib=None,
    optimized=True,
    gen_python_methods=True,
    stdlib=None,
    extra_rlc_args=[],
    parallel=False,
    action="play",
) -> Program:
    tmp_dir = mkdtemp()
    (command_line_python, compiler) = _make_cl_args(tmp_dir, sources=sources, rlc_compiler=rlc_compiler, rlc_includes=rlc_includes, rlc_runtime_lib=rlc_runtime_lib, optimized=optimized, gen_python_methods=gen_python_methods, stdlib=stdlib, extra_rlc_args=extra_rlc_args, pyrlc_runtime_lib=pyrlc_runtime_lib, action=action)
    if parallel:
        from concurrent.futures import ThreadPoolExecutor
        with ThreadPoolExecutor(max_workers=1) as pool:
            wrapper = pool.submit(run, command_line_python, check=True)
            run(compiler, check=True)
            wrapper.result()
    else:
        run(command_line_python, check=True)
        run(compiler, check=True)
    return Program(str(Path(tmp_dir) / Path("wrapper.py")), tmp_dir, action)


def generate(
    sources=[],
    entry="main",
    rlc_compiler="rlc",
    rlc_includes=[],
    stdlib=None,
    extra_rlc_args=[],
    output=None,
) -> str:
    """Runs the function entry of the program with the interpreter and
    returns the String it returns, as generators write it. The text is also
    written to output, when given."""
    if output is None:
        output = Path(mkdtemp()) / "generated.txt"
    command = [rlc_compiler, *[str(source) for source in sources],
               f"--interpret={entry}", "-o", str(output)]
    result = run(
        command + _include_args(rlc_includes, stdlib) + extra_rlc_args,
        capture_output=True,
        text=True,
    )
    if result.returncode != 0:
        raise RuntimeError(
            f"generator {entry} failed:\n{result.stdout}{result.stderr}")
    return Path(output).read_text()


def generate_module(name, sources=[], entry="main", **kwargs) -> ModuleType:
    """Like generate, for a generator that writes Python: imports the
    result as the module name."""
    output = Path(mkdtemp()) / f"{name}.py"
    generate(sources, entry, output=output, **kwargs)
    return load_generated_module(name, output)


def load_generated_module(name, output) -> ModuleType:
    """Imports as the module name a file that generate wrote earlier."""
    # not cached like import_file: each generation is a new module
    loader = machinery.SourceFileLoader(name, str(output))
    module = util.module_from_spec(util.spec_from_loader(name, loader))
    loader.exec_module(module)
    return module
