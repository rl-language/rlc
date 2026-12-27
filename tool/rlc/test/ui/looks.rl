# Colors that let what is behind through, backgrounds of two colors, shadows,
# WithButtons and Centered, for both backends.
# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.py
# RUN: python %S/looks_test.py %pyscript %s %stdlib %S
# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: %wasm_build %s %t.out %stdlib/learn.rl
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --pixel 28,28 --pixel 108,28 --pixel 188,28 --pixel 268,28 --pixel 350,9 --pixel 350,46 --pixel 350,50 --pixel 350,72 --pixel 28,110 --pixel 28,82 --pixel 74,110 --pixel 74,101 --pixel 106,110 --pixel 101,81 | FileCheck %s
# REQUIRES: has_pygame, has_wasm, has_playwright
# UNSUPPORTED: interpret

# CODE: color = (0, 0, 0, 127)
# CODE: fade = (0, 0, 200)
# CODE-NEXT: shadow = 12
# CODE: style = dict(button=(200, 100, 0), button_radius=16, padding=20)
# CODE: middle = True
import ui.scene
import action

@classes
act play() -> Game:
    frm number = 7
    act wait()
    number = 8

fun half(Game game) -> Rgb:
    return rgb(200, 0, 0, 50)

fun corners(Game game) -> Vector<Pixel>:
    let points : Vector<Pixel>
    points.append(pixel(0, 0))
    points.append(pixel(40, 0))
    points.append(pixel(40, 40))
    points.append(pixel(0, 40))
    return points

cls Pixel:
    Int x
    Int y

fun pixel(Int x, Int y) -> Pixel:
    let result : Pixel
    result.x = x
    result.y = y
    return result

using White = Filled<Rectangle{width: 74, height: 40, color: white}>

map to_scene:
    Game -> Column<
        Row<
            Layers<White, Filled<Rectangle{width: 40, height: 40, color: Rgb{r: 0, g: 0, b: 0, transparency: 50}}>>,
            Layers<White, Tinted<half, Filled<Rectangle{width: 40, height: 40, color: tint}>>>,
            Layers<White, Polygon<corners, Stroke{color: Rgb{r: 0, g: 0, b: 0, transparency: 50}}>>,
            Layers<White, Boxed<Area{width: 40, height: 40, color: Rgb{r: 0, g: 200, b: 0, transparency: 50}}, Caption<"">>>,
            Filled<Rectangle{width: 60, height: 40, color: Rgb{r: 200, g: 0, b: 0}, fade: Rgb{r: 0, g: 0, b: 200}, shadow: 12}>
        >,
        Boxed<Area{height: 20}, Caption<"">>,
        Centered<Row<
            Filled<Rectangle{width: 40, height: 50, color: blue}>,
            Filled<Rectangle{width: 40, height: 10, color: red}>,
            WithButtons<Buttons{color: Rgb{r: 200, g: 100, b: 0}, radius: 16, padding: 20}, Unmarked<Button<" ", OnClick<GameWait>>>>
        >>
    >

# halves over white
# CHECK: pixel 28,28 is 12{{[678]}},12{{[678]}},12{{[678]}}
# CHECK-NEXT: pixel 108,28 is 22{{[678]}},12{{[678]}},12{{[678]}}
# CHECK-NEXT: pixel 188,28 is 12{{[678]}},12{{[678]}},12{{[678]}}
# CHECK-NEXT: pixel 268,28 is 12{{[678]}},22{{[678]}},12{{[678]}}
# from one color to the other, then a shadow, and nothing below it
# CHECK-NEXT: pixel 350,9 is {{19[0-9]}},0,{{[0-9]}}
# CHECK-NEXT: pixel 350,46 is {{[0-9]}},0,{{19[0-9]}}
# CHECK-NEXT: pixel 350,50 is {{1[3-9][0-9]}}
# CHECK-NEXT: pixel 350,72 is 250,250,250
# in the middle of the row, whose highest is the button with round corners
# CHECK-NEXT: pixel 28,110 is 0,0,255
# CHECK-NEXT: pixel 28,82 is 250,250,250
# CHECK-NEXT: pixel 74,110 is 255,0,0
# CHECK-NEXT: pixel 74,101 is 250,250,250
# CHECK-NEXT: pixel 106,110 is 200,100,0
# CHECK-NEXT: pixel 101,81 is 250,250,250
