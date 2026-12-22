# RUN: rlc %S/table_ui.rl %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.mjs
# RUN: node --check %t.mjs
# RUN: %wasm_build %S/table_ui.rl %t.out %stdlib/learn.rl
# RUN: rm -rf %t.assets && mkdir %t.assets
# RUN: python -c "import os, pygame, shutil; shutil.copy(os.path.join(os.path.dirname(pygame.__file__), pygame.font.get_default_font()), os.path.join(r'%t.assets', 'font.ttf'))"
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --viewer 1 --assets %t.assets --print "ui.targets()[0].rect.x" --print "ui.ctx.pictures.loaded.get('font.ttf').status" --click TakeSpot:0,1 --print "ui.game.tokens" --print "ui.targets()[0].rect.x" --random 6 | FileCheck %s
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --program 1=rl:choose --click TakeSpot:0,1 --print "ui.game.tokens" --print "ui.game.current" --click TakeSpot:2,1 --print "ui.game.tokens" | FileCheck %s --check-prefix=PLAYER
# REQUIRES: has_wasm, has_playwright, has_pygame
# UNSUPPORTED: interpret

# The table of table_ui.rl in headless Chromium.

# CODE-DAG: return pixel(state, "seat_at", i, state.viewer);
# CODE-DAG: return pixel(state, "token_at", this.choices[0], state.viewer);
# CODE-DAG: static style = { font_size: 30, font_face: "font.ttf", bold: true };
# CODE-DAG: static asks_viewer = true;
# CODE-DAG: class GameWrap extends Wrap {

# The second player sees the first target at the right.
# CHECK: ui.targets()[0].rect.x = 139
# CHECK-NEXT: ui.ctx.pictures.loaded.get('font.ttf').status = ready
# CHECK-NEXT: click TakeSpot 0 1: changed
# CHECK-NEXT: tokens = 11
# CHECK-NEXT: rect.x = 139
# CHECK-NEXT: random clicks
# CHECK-NEXT: page errors 0

# The player leaves a multiple of four after each move of the first.
# PLAYER: click TakeSpot 0 1: changed
# PLAYER-NEXT: tokens = 8
# PLAYER-NEXT: current = 0
# PLAYER-NEXT: click TakeSpot 2 1: changed
# PLAYER-NEXT: tokens = 4
# PLAYER-NEXT: page errors 0
