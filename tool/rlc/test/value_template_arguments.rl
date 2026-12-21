# RUN: rlc %s -o %t -i %stdlib 2>&1 | FileCheck %s
# RUN: %t%exeext
# RUN: rlc %s --format -i %stdlib 2>/dev/null > %t.rl
# RUN: rlc %t.rl --format -i %stdlib 2>/dev/null | diff %t.rl -
# RUN: FileCheck %s --check-prefix=FORMAT --input-file %t.rl

import string

enum Palette:
    none
    red
    blue

cls Rgb:
    Int r
    Int g
    Int b

cls Face:
    StringLiteral text
    Palette | Rgb color

cls Text:
    StringLiteral prefix
    StringLiteral method
    StringLiteral suffix

cls<Text T> Label:
    Bool unused

cls<StringLiteral Name> Field:
    Bool unused

cls<Float F> Scale:
    Bool unused

cls<Face[3] Faces> Cell:
    Bool unused

cls<Palette P> Tint:
    Bool unused

cls<Float F, Bool B, Byte Y> Misc:
    Bool unused

# the formatter keeps literals as written and breaks types longer than a line
# FORMAT: using Mark = Cell<[
# FORMAT-NEXT: Face{},
# FORMAT-NEXT: Face{text: "X", color: red},
# FORMAT-NEXT: Face{"O", Rgb{120, 150, 230}}
# FORMAT-NEXT: ]>
using Mark = Cell<[
    Face{},
    Face{text: "X", color: red},
    Face{"O", Rgb{120, 150, 230}}
]>
using Turn = Label<Text{prefix: "player ", method: "current_player"}>
# FORMAT: using LongTurn = Label<Text{
# FORMAT-NEXT: prefix: "the player who moves now is ",
# FORMAT-NEXT: method: "current_player",
# FORMAT-NEXT: suffix: "!"
# FORMAT-NEXT: }>
using LongTurn = Label<Text{prefix: "the player who moves now is ", method: "current_player", suffix: "!"}>

map to_ui:
    Int -> Mark
    # FORMAT: Float -> Misc<-1.5, true, 7>
    Float -> Misc<-1.5, true, 7>
    Bool -> Tint<Palette::blue>

fun<Text T> prefix(Label<T> label) -> StringLiteral:
    return T.prefix

fun<StringLiteral Name> name(Field<Name> field) -> StringLiteral:
    return Name

fun<Face[3] Faces> second(Cell<Faces> cell) -> StringLiteral:
    return Faces[1].text

fun<Face[3] Faces> third_blue(Cell<Faces> cell) -> Int:
    let color = Faces[2].color
    if color is Rgb:
        return color.b
    return 0

fun<Float F> scale(Scale<F> s) -> Float:
    return F

fun<Palette P> tint(Tint<P> t) -> Int:
    return P.as_int()

fun main() -> Int:
    # CHECK: remark: Cell<[
    # CHECK-NEXT: {{^}}    Face{},
    # CHECK-NEXT: {{^}}    Face{text: "X", color: red},
    # CHECK-NEXT: {{^}}    Face{text: "O", color: Rgb{r: 120, g: 150, b: 230}}
    # CHECK-NEXT: {{^}}]>
    static_print(to_ui(Int))
    # CHECK: Misc<-1.5, true, 7>
    static_print(to_ui(Float))
    # CHECK: Tint<blue>
    static_print(to_ui(Bool))
    # CHECK: Label<Text{prefix: "player ", method: "current_player"}>
    static_print(type Turn)
    let turn : Turn
    let field : Field<"slots">
    let mark : Mark
    let sc : Scale<0.5>
    let t : Tint<blue>
    let t2 : Tint<Palette::red>
    let same : Tint<Palette::blue>
    t = same
    if !(s(prefix(turn)) == "player "):
        return 1
    if !(s(name(field)) == "slots"):
        return 2
    if !(s(second(mark)) == "X"):
        return 3
    if third_blue(mark) != 230:
        return 4
    if scale(sc) != 0.5:
        return 5
    if tint(t) != 2:
        return 6
    if tint(t2) != 1:
        return 7
    return 0
