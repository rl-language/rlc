"""Draws the class based pygame interface of a game and clicks it, for the
tests of stdlib/ui/python_classes.rl. The Python counterpart of
canvas_drive.cjs.

    classes_drive.py PYSCRIPT SOURCE STDLIB INCLUDE [--random N]

Prints the clickable widgets of the first frame, then makes N clicks chosen
among the legal ones with a fixed seed, each of which must change the game,
and clicks one target where no click is legal, which must not.
"""
import argparse
import os
import random
import sys

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from rlc import generate_module, stdlib_file
from rlc.pygame_ui.base import Context, Theme, dispatch, draw, prepare, window_size

parser = argparse.ArgumentParser()
parser.add_argument("pyscript")
parser.add_argument("source")
parser.add_argument("stdlib")
parser.add_argument("include")
parser.add_argument("--random", type=int, default=0)
options = parser.parse_args()

args = make_rlc_argparse("drive", description="class drive").parse_args(
    [options.source, "-i", options.include, "--stdlib", options.stdlib, "--rlc", "rlc"]
)
entry = stdlib_file("ui/pygame_classes_entry.rl", args.rlc, args.stdlib)
module = generate_module(
    "classes_ui", [args.source_file, entry], "emit_ui",
    rlc_compiler=args.rlc, rlc_includes=list(args.include), stdlib=args.stdlib,
)
root = module.build()
failed = False


def legal(ctx, state):
    return [(node, button) for node in ctx.targets for button in node.buttons
            if prepare(state, node, button) is not None]


def snapshot(ctx, state):
    """What a click can change: the bytes of the game and the legal clicks."""
    return bytes(state.state), [(tuple(node.rect), button) for node, button in legal(ctx, state)]


def click(ctx, state, node, button):
    event = pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=node.rect.center, button=button)
    dispatch(ctx, state, event)


with load_program_from_args(args, optimize=True) as program:
    state = program.start()
    pygame.font.init()
    ctx = Context(Theme())

    def frame():
        surface = pygame.Surface(window_size(root, state.state, ctx))
        draw(surface, root, state.state, ctx, state)

    frame()
    names = {}
    for node in ctx.targets:
        names[type(node).__name__] = names.get(type(node).__name__, 0) + 1
    print(f"targets {len(ctx.targets)}")
    for name in sorted(names):
        print(f"  {name} {names[name]}")
    print(f"legal {len(legal(ctx, state))}")

    rng = random.Random(12345)
    made = 0
    while made < options.random:
        choices = legal(ctx, state)
        if not choices:
            break
        node, button = rng.choice(choices)
        before = snapshot(ctx, state)
        click(ctx, state, node, button)
        frame()
        if snapshot(ctx, state) == before:
            print(f"FAIL: a legal click on {type(node).__name__} with {button} did nothing")
            failed = True
        made += 1
    print(f"random clicks {made}")

    # a click that is not legal, where no legal click lies underneath
    allowed = legal(ctx, state)
    refused = [(node, button) for node in ctx.targets for button in node.buttons
               if not any(other.rect.collidepoint(node.rect.center) and b == button
                          for other, b in allowed)]
    if refused:
        node, button = refused[0]
        before = snapshot(ctx, state)
        click(ctx, state, node, button)
        frame()
        if snapshot(ctx, state) != before:
            print(f"FAIL: an illegal click on {type(node).__name__} with {button} changed the game")
            failed = True
        print(f"refused {type(node).__name__} {button}")
sys.exit(1 if failed else 0)
