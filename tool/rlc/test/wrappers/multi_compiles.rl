# Two programs compiled separately can be loaded and used by the same python
# process.
# RUN: split-file %s %t
# RUN: mkdir -p %t/first %t/second
# RUN: rlc %t/first.rl -o %t/first/wrapper.py -i %stdlib --python -O2
# RUN: rlc %t/first.rl -o %t/first/lib%sharedext -i %stdlib --shared -O2
# RUN: rlc %t/second.rl -o %t/second/wrapper.py -i %stdlib --python -O2
# RUN: rlc %t/second.rl -o %t/second/lib%sharedext -i %stdlib --shared -O2
# RUN: python %t/to_run.py | FileCheck %s

# CHECK: 1
# CHECK-NEXT: 2

#--- first.rl

fun first() -> Int:
    return 1

#--- second.rl

fun second() -> Int:
    return 2

#--- to_run.py
import importlib.util
import os

dir = os.path.dirname(os.path.realpath(__file__))


def load(name):
    path = os.path.join(dir, name, "wrapper.py")
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


first = load("first")
second = load("second")
print(first.first())
print(second.second())
