# InputBlocking, for both backends.
# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: python %S/input_blocking_test.py %pyscript %s %stdlib %S
# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: %wasm_build %s %t.out %stdlib/learn.rl
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --click 0,1 --click 1,1 --wheel 60,60,2000 --pixel 150,160 --wheel 60,160,2000 --pixel 150,160 | FileCheck %s
# REQUIRES: has_pygame, has_wasm, has_playwright
# UNSUPPORTED: interpret
import ui.scene
import action

@classes
act play() -> Game:
    frm behind = 0
    frm inside = 0
    frm around = 0
    frm open = true
    while behind < 9:
        actions:
            act press()
            behind = behind + 1
            act choose()
            inside = inside + 1
            act touch()
            around = around + 1
            act toggle()
            open = !open

fun is_open(Game game) -> Bool:
    return game.open

# a board of 200 pixels, red at first and blue on the right, behind a menu of
# 100 by 120 pixels with a button of 40 pixels in its corner
using Left = Filled<Rectangle{width: 100, height: 200, color: Rgb{r: 200, g: 0, b: 0}}>
using Right = Filled<Rectangle{width: 100, height: 200, color: Rgb{r: 0, g: 0, b: 200}}>
using Tip = Filled<Rectangle{width: 30, height: 30, color: Rgb{r: 200, g: 200, b: 0}}>
using Back = Filled<Rectangle{width: 100, height: 120, color: Rgb{r: 0, g: 150, b: 0}}>
using Choice = Filled<Rectangle{width: 40, height: 40, color: Rgb{r: 10, g: 10, b: 10}}>

fun is_clickable(Left kind):
    return

fun is_clickable(Choice kind):
    return

using Board = Viewport<View{width: 200, height: 200}, WithTooltip<WithSizes<Sizes{gap: 0}, Row<WithEvents<Left, Events<OnClick<GamePress>, OnRightClick<GameToggle>>>, Right>>, Tip>>
using Menu = InputBlocking<Layers<Back, WithEvents<Choice, OnClick<GameChoose>>>>

map to_scene:
    Game -> Unmarked<Boxed<Area{width: 200, height: 200}, Layers<Board, When<is_open, Menu>>>>

# the middle of the board is behind the menu, whose button works
# CHECK: click {{.*}} 0 1: unchanged
# CHECK-NEXT: click {{.*}} 1 1: changed
# the wheel moves the board only beside the menu
# CHECK-NEXT: pixel 150,160 is 0,0,200
# CHECK-NEXT: pixel 150,160 is 200,0,0
# CHECK-NEXT: page errors 0
