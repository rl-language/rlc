# Compiling the same program twice must give identical outputs. The
# compiler used to iterate containers ordered by the addresses of types
# and operations, which changed the order of declarations, wrapper
# methods and graph nodes from one run to the next.

# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --rlc -o %t.rlc.1
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --rlc -o %t.rlc.2
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --rlc -o %t.rlc.3
# RUN: diff %t.rlc.1 %t.rlc.2
# RUN: diff %t.rlc.1 %t.rlc.3
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --dot -o %t.dot.1
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --dot -o %t.dot.2
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --dot -o %t.dot.3
# RUN: diff %t.dot.1 %t.dot.2
# RUN: diff %t.dot.1 %t.dot.3
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --python -o %t.python.1
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --python -o %t.python.2
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --python -o %t.python.3
# RUN: diff %t.python.1 %t.python.2
# RUN: diff %t.python.1 %t.python.3
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --ruby -o %t.ruby.1
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --ruby -o %t.ruby.2
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --ruby -o %t.ruby.3
# RUN: diff %t.ruby.1 %t.ruby.2
# RUN: diff %t.ruby.1 %t.ruby.3
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --c-sharp -o %t.c-sharp.1
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --c-sharp -o %t.c-sharp.2
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --c-sharp -o %t.c-sharp.3
# RUN: diff %t.c-sharp.1 %t.c-sharp.2
# RUN: diff %t.c-sharp.1 %t.c-sharp.3
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --header -o %t.header.1
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --header -o %t.header.2
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --header -o %t.header.3
# RUN: diff %t.header.1 %t.header.2
# RUN: diff %t.header.1 %t.header.3
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --godot -o %t.godot.1
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --godot -o %t.godot.2
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --godot -o %t.godot.3
# RUN: diff %t.godot.1 %t.godot.2
# RUN: diff %t.godot.1 %t.godot.3
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --new-header -o %t.new-header.1
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --new-header -o %t.new-header.2
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --new-header -o %t.new-header.3
# RUN: diff %t.new-header.1 %t.new-header.2
# RUN: diff %t.new-header.1 %t.new-header.3
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --ir -o %t.ir.1
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --ir -o %t.ir.2
# RUN: rlc %S/examples/black_jack.rl -i %stdlib -i %S/examples --ir -o %t.ir.3
# RUN: diff %t.ir.1 %t.ir.2
# RUN: diff %t.ir.1 %t.ir.3
