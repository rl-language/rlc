# The Python tools with a game whose action is not called play.
#
# RUN: rm -rf %t && mkdir %t
# RUN: python %pyscript/solve.py %S/other_action.rl --stdlib %stdlib --rlc rlc --action duel
# RUN: python %pyscript/learn.py %S/other_action.rl --stdlib %stdlib --rlc rlc --action duel --total-steps 100 --envs 4 --steps-per-env 25 -o %t/network --model-save-frequency 1
# RUN: python %pyscript/play.py %S/other_action.rl --stdlib %stdlib --rlc rlc --action duel %t/network
# RUN: python %pyscript/search.py %S/other_action.rl --stdlib %stdlib --rlc rlc --action duel --total-steps 100 --set envs=4 --set steps_per_env=25 --set eval_games=2 -p epochs=1 --metric random --no-tensorboard --output-dir %t/search
# RUN: not python %pyscript/solve.py %S/other_action.rl --stdlib %stdlib --rlc rlc --action duet 2>&1 | FileCheck %s
#
# CHECK: the program has no action duet
# UNSUPPORTED: interpret
