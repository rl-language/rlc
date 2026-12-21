# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=TREE
# RUN: FileCheck %s --input-file %t.py
# RUN: env SDL_VIDEODRIVER=dummy python %pyscript/play_ui.py %s --stdlib %stdlib --rlc rlc --frames 6 --move-every 1 --fps 1000 --seed 1
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

# the kinds that ui.scene gives to the types no rule of the program names
import ui.pygame
import action
import machine_learning

enum Phase:
    setup
    playing
    over

cls Piece:
    Int x
    Int y

@classes
act play() -> Game:
    frm phase : Phase
    frm round : BInt<1, 7>
    frm pieces : BoundedVector<Piece, 4>
    frm history : Vector<Int>
    frm secret : Hidden<Int>
    frm points : HiddenInformation<Int>
    act add(Int x) {x >= 0, x < 3}
    let piece : Piece
    piece.x = x
    pieces.append(piece)
    history.append(x)
    phase.from_int(1)

fun show() -> Int:
    # TREE: remark: Fields<
    # TREE-NEXT: {{^}}    Label<Text{}>,
    # TREE-NEXT: {{^}}    EnumLabel,
    # TREE-NEXT: {{^}}    Field<"value">,
    # TREE-NEXT: {{^}}    List,
    # TREE-NEXT: {{^}}    List,
    # TREE-NEXT: {{^}}    Field<"value">,
    # TREE-NEXT: {{^}}    Field<"value">
    # TREE-NEXT: {{^}}>
    static_print(to_scene(Game))
    # TREE: remark: Fields<Label<Text{}>, Label<Text{}>>
    static_print(to_scene(Piece))
    return 0

# CHECK: "phase": Label(names(["setup", "playing", "over"])),
# CHECK: "round": Field("value", Label()),
# CHECK: "pieces": List(lambda: Fields({
# CHECK: "x": Label(),
# CHECK: "history": List(lambda: Label()),
# CHECK: "secret": Field("value", Label()),
# CHECK: "points": Field("value", Label()),
