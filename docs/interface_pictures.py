"""Draws the pictures of the guide on interfaces from the code in its pages.

    python docs/interface_pictures.py --rlc RLC [--only NAME ...] [--check]

In a page, <!-- draw NAME --> before a block of code draws the interface that
the block describes in imgs/ui/NAME.png. <!-- draw NAME with OTHER --> adds the
block OTHER before it, and <!-- code NAME --> only names a block. The first part
of a name says which game the interface is of. SCENES tells what happens in the
game before the picture.

A row of a table that starts with a widget and a picture imgs/ui/w_NAME.png
shows that widget, for the game of the block named widgets_functions.

With --check the interfaces are only generated, to find the code that no longer
works."""
import argparse
import os
import re
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import mkdtemp

DOCS = Path(__file__).resolve().parent
ROOT = DOCS.parent
os.environ.setdefault("SDL_VIDEODRIVER", "dummy")
sys.path.insert(0, str(ROOT / "python"))

PAGES = ["game-interfaces.md", "interface-widgets.md"]
EXAMPLES = DOCS / "sphinx_doc" / "examples" / "interfaces"
PICTURES = DOCS / "sphinx_doc" / "imgs" / "ui"
GAMES = {"tic": "tic_tac_toe", "battle": "battle", "widgets": "widgets"}
INCLUDES = [EXAMPLES, ROOT / "tool" / "rlc" / "test"]


def act(name, **values):
    """An action of the game, made without the mouse."""
    return ("act", name, values)


def click(widget, button=1):
    """A click on the widget of that number, of those that can be clicked."""
    return ("click", widget, button)


def mouse(widget):
    """The mouse over a widget, which stays there."""
    return ("mouse", widget, None)


def rest(widget):
    """The mouse over the WithTooltip of that number."""
    return ("rest", widget, None)


def zoom(x, y, factor):
    """The wheel of the mouse at a pixel."""
    return ("zoom", (x, y), factor)


def wait(milliseconds):
    return ("wait", milliseconds, None)


MARKS = [act("GameMark", x=x, y=y) for x, y in ((1, 1), (0, 0), (2, 0))]
# What happens in the game before a picture, and who looks at it.
SCENES = {
    "tic_start": MARKS,
    "tic_grid": MARKS,
    "tic_marks": MARKS,
    "tic_turn": MARKS,
    "tic_clicks": MARKS + [mouse(5)],
    "battle_select": [click(0)],
    "battle_when": [act("GameShoot", soldier=0, target=2)],
    "battle_tooltip": [mouse(2)],
    "battle_beside": [rest(0)],
    "battle_viewport": [zoom(300, 110, 2.5)],
    "battle_animation": [act("GameShoot", soldier=1, target=3), wait(240)],
    "battle_glides": [act("GameMove", soldier=0, direction=1), wait(150)],
}
VIEWERS = {"battle_secret": {"_0": 0, "_1": 1}}


def read_pages():
    """The code of each named block, the drawn ones and the rows of widgets."""
    # the first picture is that of a game without rules
    blocks, drawn, widgets = {"tic_start": ""}, ["tic_start"], []
    for page in PAGES:
        path = DOCS / "sphinx_doc" / page
        if not path.exists():
            continue
        text = path.read_text()
        for kind, name, base, code in re.findall(
                r"<!-- (draw|code) (\w+)(?: with (\w+))? -->\s*```rl\n(.*?)```", text, re.S):
            blocks[name] = (blocks[base] + "\n" if base else "") + code
            if kind == "draw":
                drawn.append(name)
        widgets += re.findall(r"^\| `([^`]+)` \| !\[[^\]]*\]\(imgs/ui/(w_\w+)\.png\)", text, re.M)
    return blocks, drawn, widgets


def write_program(directory, name, code):
    path = Path(directory) / f"{name}.rl"
    path.write_text(f"import {GAMES[name.split('_')[0]]}\nimport ui.scene\n\n{code}")
    return path


def compile_program(args, path):
    """The widgets of a program, and unless only checking the game too."""
    from command_line import load_program_from_args, make_rlc_argparse
    from play_ui import build_module

    given = [str(path), "--rlc", args.rlc, "--stdlib", str(ROOT / "stdlib"), "-i", *map(str, INCLUDES)]
    for option in ("runtime", "pyrlc"):
        if getattr(args, option):
            given += [f"--{option}", getattr(args, option)]
    options = make_rlc_argparse("pictures", description="").parse_args(given)
    module = build_module(options)
    return module, None if args.check else load_program_from_args(options)


def play(name, module, program, viewer=None):
    """The last frame of the scene of a picture, and its root widget."""
    import pygame
    from rlc.pygame_ui import Context, dispatch, draw, window_size
    from rlc.pygame_ui import base

    pygame.font.init()
    state, root, now = program.start(), module.build(), [0]
    ctx = Context(base.theme_of(root), state, viewer, base.Pictures(str(EXAMPLES)))
    ctx.tooltip_delay = -1
    ctx.clock.now = lambda: now[0]
    base.animate(ctx, state)
    pointer = None

    def frame():
        surface = pygame.Surface(window_size(root, state.state, ctx, state))
        draw(surface, root, state.state, ctx, state)
        return surface

    surface = frame()
    for what, first, second in SCENES.get(name, []):
        if what == "act":
            action = getattr(program.module, first)()
            for key, value in second.items():
                field = getattr(action, key)
                if hasattr(field, "from_int"):
                    field.from_int(value)
                elif hasattr(field, "value"):
                    field.value = value
                else:
                    setattr(action, key, value)
            assert state.can_apply(action), (name, first, second)
            state.step(action)
        elif what == "click":
            event = pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=ctx.targets[first].rect.center, button=second)
            assert dispatch(ctx, state, event), (name, "a click did nothing")
        elif what == "mouse":
            pointer = ctx.targets[first].rect.center
        elif what == "rest":
            pointer = ctx.hints[first][0].rect.center
        elif what == "zoom":
            base.zoom_at(ctx, first, second)
        else:
            now[0] += first
        surface = frame()
    if pointer:
        base.look_at(ctx, state, pointer)
        surface = frame()
        base.hover(surface, ctx, pointer)
        base.draw_tooltips(surface, ctx, pointer)
        draw_mouse(surface, pointer)
    return surface, root


def draw_mouse(surface, pos):
    import pygame

    x, y = pos
    arrow = [(0, 0), (0, 17), (4, 13), (7, 20), (10, 19), (7, 12), (12, 12)]
    corners = [(x + a, y + b) for a, b in arrow]
    pygame.draw.polygon(surface, "black", corners)
    pygame.draw.polygon(surface, "white", corners, 1)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    parser.add_argument("--rlc", default="rlc")
    parser.add_argument("--runtime", help="the runtime library of a compiler that is not installed")
    parser.add_argument("--pyrlc", help="its library for Python")
    parser.add_argument("--only", nargs="*", help="the pictures to draw")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()

    blocks, drawn, widgets = read_pages()
    directory = mkdtemp()
    programs = {name: write_program(directory, name, blocks[name]) for name in drawn}
    if widgets:
        scene = ",\n        ".join(code for code, _ in widgets)
        programs["widgets_all"] = write_program(
            directory, "widgets_all",
            blocks["widgets_functions"] + f"\nmap to_scene:\n    Game -> Column<\n        {scene}\n    >\n")
    if args.only:
        programs = {name: path for name, path in programs.items() if name in args.only}
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        built = list(pool.map(lambda path: compile_program(args, path), programs.values()))
    if args.check:
        print(f"{len(built)} interfaces generated")
        return

    import pygame

    PICTURES.mkdir(parents=True, exist_ok=True)
    for name, (module, program) in zip(programs, built):
        if name == "widgets_all":
            surface, root = play(name, module, program)
            column = root.nodes[0][0]
            for (_, picture), (node, _) in zip(widgets, column.nodes):
                pygame.image.save(surface.subsurface(node.rect.inflate(6, 6).clip(surface.get_rect())),
                                  str(PICTURES / f"{picture}.png"))
            continue
        for suffix, viewer in VIEWERS.get(name, {"": None}).items():
            surface, _ = play(name, module, program, viewer)
            pygame.image.save(surface, str(PICTURES / f"{name}{suffix}.png"))
    print(f"{len(programs)} programs drawn")


if __name__ == "__main__":
    main()
