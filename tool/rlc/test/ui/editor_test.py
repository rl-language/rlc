"""Inspect a rendered square without applying a move or launching a real editor."""
import json
import os
from pathlib import Path
import sys
from unittest.mock import patch

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from play_ui import build_ui
from rlc.pygame_ui import Context, Theme, draw, editor, run
from rlc.pygame_ui.base import Label

source, stdlib, includes = sys.argv[2:]
args = make_rlc_argparse("test", description="editor test").parse_args(
    [source, "-i", includes, "--stdlib", stdlib, "--rlc", "rlc"]
)
args.editor = True
root = build_ui(args)
with load_program_from_args(args, optimize=True) as program:
    state = program.start()
    pygame.font.init()
    ctx = Context(Theme())
    ctx.inspectable = []
    surface = pygame.Surface((800, 800))
    draw(surface, root, state.state, ctx, state)
    pos = ctx.targets[5].rect.center
    node, scene = editor.target(ctx, pos)
    _, event = editor.target(ctx, pos, True)
    assert node.indices == (1, 2)
    assert node.ui_source[0] == "Game.board.slots[i0][i1]"
    for location, text in [(scene, "Mark"), (event, "OnClick")]:
        file, line, column = location.rsplit(":", 2)
        assert Path(file).samefile(source)
        assert Path(file).read_text().splitlines()[int(line)-1][int(column)-1:].startswith(text)
    editor.highlight(surface, ctx, pos)
    lines = editor.tooltip_lines(ctx, ["Game.board.slots[2][1]" * 4], 150)
    assert len(lines) > 1
    assert all(line.get_width() <= 150 and line.get_height() == ctx.render("Game").get_height()
               for line in lines)
    clicks = [pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=pos, button=b) for b in (1, 3)]
    before = state.as_byte_vector()
    with patch.dict(os.environ, RLC_EDITOR="code"), patch("pygame.event.get", return_value=clicks), \
            patch("pygame.key.get_mods", return_value=pygame.KMOD_CTRL), patch("subprocess.Popen") as launch:
        run(root, state, frames=1, editor_mode=True)
        assert all("--reuse-window" in call.args[0] for call in launch.call_args_list)
        assert [call.args[0][-1] for call in launch.call_args_list] == [
            str(Path(source).resolve()) + ":" + loc.rsplit(":", 2)[1] + ":" + loc.rsplit(":", 2)[2]
            for loc in (scene, event)]
        assert state.as_byte_vector() == before

# A reused class can have two distinct source positions.
a = editor.located(Label, "Game.health", "a.rl:1:2")(())
b = editor.located(Label, "Game.mana", "a.rl:2:2")(())
assert type(a) is type(b) and a.ui_source != b.ui_source
with patch.dict(os.environ, RLC_EDITOR="vim"), patch("shutil.which", return_value="terminal"), \
        patch.object(sys, "platform", "linux"):
    assert editor.editor_command("a b.rl:12:34")[-4:] == [
        "vim", "+normal! 12G34|", "--", str(Path("a b.rl").resolve())]

    session = editor.VimSession()
    command = editor.editor_command("a.rl:3:4", session)
    directory = Path(command[command.index("-S") + 1]).parent
    assert editor.editor_command("b.rl:5:6", session) is None
    (directory / "pid").write_text(str(os.getpid()))
    (directory / "starting").unlink()
    assert editor.editor_command("c d.rl:7:8", session) is None
    assert json.loads((directory / "jump").read_text()) == [str(Path("c d.rl").resolve()), 7, 8]
    (directory / "pid").unlink()
    assert "-S" in editor.editor_command("a.rl:3:4", session)
    session.directory.cleanup()
