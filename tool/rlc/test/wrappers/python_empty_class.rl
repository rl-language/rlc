# RUN: split-file %s %t
# RUN: rlc %t/source.rl -o %t/lib%sharedext -i %stdlib --shared --pyrlc-lib=%pyrlc_lib
# RUN: rlc %t/source.rl -o %t/wrapper.py -i %stdlib --python
# RUN: python %t/to_run.py

#--- source.rl
@classes
act play() -> Game:
    actions:
        act stop()
        act wait()

# an alternative of classes that have no fields
fun waiting() -> AnyGameAction:
    let result : AnyGameAction
    let wait : GameWait
    result = wait
    return result

#--- to_run.py
import ctypes
import wrapper

assert ctypes.sizeof(wrapper.GameWait) == 1
assert ctypes.sizeof(wrapper.AnyGameAction) == 16
waiting = wrapper.waiting()
assert waiting[wrapper.GameStop] is None
assert isinstance(waiting[wrapper.GameWait], wrapper.GameWait)
