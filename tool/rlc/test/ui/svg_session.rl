# RUN: split-file %s %t.dir
# RUN: rlc %S/tic_tac_toe_ui.rl %stdlib/ui/svg_entry.rl -i %stdlib -i %S/.. --interact=interact_svg < %t.dir/marks -o %t.out
# RUN: python %S/svg_check.py %pyscript marks %t.out
# RUN: rlc %S/computed_collection.rl %stdlib/ui/svg_entry.rl -i %stdlib --interact=interact_svg < %t.dir/take -o %t.out
# RUN: python %S/svg_check.py %pyscript take %t.out
# RUN: rlc %S/private_turns.rl %stdlib/ui/svg_entry.rl -i %stdlib --interact=interact_svg < %t.dir/take -o %t.out
# RUN: python %S/svg_check.py %pyscript cards %t.out
# RUN: rlc %S/../examples/space_hulk/ui.rl %stdlib/ui/svg_entry.rl -i %stdlib -i %S/../examples/space_hulk --interact=interact_svg < %t.dir/orders -o %t.out
# RUN: python %S/svg_check.py %pyscript orders %t.out
# RUN: rlc %t.dir/dual.rl %stdlib/ui/svg_entry.rl -i %stdlib --interact=interact_svg < %t.dir/right -o %t.out
# RUN: python %S/svg_check.py %pyscript dual %t.out
# UNSUPPORTED: interpret

#--- marks
click 9
click 1
click 1
#--- take
click 0
click 0
#--- orders
click 1
click 0
click 0
click 7
#--- right
click 1
#--- dual.rl
import ui.scene
import action

@classes
act play() -> Game:
    frm count = 0
    while count == 0:
        act add(Int n)
        count = n

map to_scene:
    Game -> Column<Button<"A & <B>", Events<OnClick<GameAdd, Constant<1>>, OnRightClick<GameAdd, Constant<2>>>>, Field<Game.count>>
