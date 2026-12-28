"""Draws the class based pygame interface of a game and clicks it, for the
tests of stdlib/ui/interface.rl. The Python counterpart of
canvas_drive.cjs.

    classes_drive.py PYSCRIPT SOURCE STDLIB INCLUDE [--random N] [--actions]
                     [--coverage N] [--chance]

Prints the clickable widgets of the first frame, then makes N clicks chosen
among the legal ones with a fixed seed, each of which must change the game,
and clicks one target where no click is legal, which must not. With
--actions, the list of legal actions is shown beside the game.

With --coverage N, then plays N random actions and checks before each one
that every legal action, as enumerate lists them, has a click that does
what the action does, with some selection. The program must be built with
stdlib/learn.rl, as rlc.program does.

Before each of these clicks and actions, it also compares the legal clicks of
the window with those that `show` of stdlib/ui/show.rl writes for the same
game, viewer and selection.

With --chance, the turns of chance are played at random before each frame.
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
from rlc.pygame_ui.base import (
    Context, Theme, WithActionList, Players, as_text, dispatch, draw, prepare, selection,
    window_size,
)

parser = argparse.ArgumentParser()
parser.add_argument("pyscript")
parser.add_argument("source")
parser.add_argument("stdlib")
parser.add_argument("include")
parser.add_argument("--random", type=int, default=0)
parser.add_argument("--actions", action="store_true")
parser.add_argument("--coverage", type=int, default=0)
parser.add_argument("--chance", action="store_true")
options = parser.parse_args()

args = make_rlc_argparse("drive", description="class drive").parse_args(
    [options.source, "-i", options.include, "--stdlib", options.stdlib, "--rlc", "rlc"]
)
entry = stdlib_file("ui/pygame_entry.rl", args.rlc, args.stdlib)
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
    """What a click can change: the game, as text since parts of it are on
    the heap, the selection and the legal clicks."""
    return (as_text(state.module.to_string(state.state)), dict(selection(state)),
            [(tuple(node.rect), button) for node, button in legal(ctx, state)])


def outcome(state, effect):
    """The text of the game after effect, an action or a function to call,
    which leaves the game and the selection of state as they were."""
    game = state.state
    chosen = selection(state)
    saved = dict(chosen)
    state.state = game.clone()
    try:
        if callable(effect):
            effect()
        else:
            state.module.apply(effect, state.state)
        return as_text(state.module.to_string(state.state))
    finally:
        state.state = game
        chosen.clear()
        chosen.update(saved)


def selections(ctx, state):
    """The selections a click can make, and the empty one."""
    found = [{}]
    for node in ctx.targets:
        for button in node.buttons:
            chosen = selection(state)
            saved = dict(chosen)
            effect = node.action(state, button)
            if callable(effect) and getattr(effect, "__name__", "") == "effect":
                chosen.clear()
                effect()
                if dict(chosen) not in found:
                    found.append(dict(chosen))
            chosen.clear()
            chosen.update(saved)
    return found


def described(state, effect, button):
    """A legal click as shown_targets of show_probe.rl writes it."""
    module = state.module
    if not callable(effect):
        action = module.AnyGameAction()
        action.assign(effect)
        return f"{button} {as_text(module.shown_action(action))}"
    chosen = selection(state)
    saved = dict(chosen)
    # a click on what is selected already forgets it, so nothing must be
    chosen.clear()
    effect()
    [(name, value)] = chosen.items()
    chosen.clear()
    chosen.update(saved)
    return f"{button} select {name} {value}"


different = set()
# the clicks of the list that --actions adds, which is not in the scene
listed = []


def compare_with_show(ctx, state):
    """Whether show offers the same clicks as the window."""
    global failed
    module = state.module
    window = sorted(described(state, prepare(state, node, button), button)
                    for node, button in legal(ctx, state)
                    if not any(node is item for item in listed))
    selections = module.no_selections()
    for name, value in selection(state).items():
        module.add_selection(selections, name, value)
    viewer = {None: -1, "all": -2}.get(ctx.viewer, ctx.viewer)
    shown = sorted(as_text(module.shown_targets(state.state, viewer, selections)).splitlines())
    for text in sorted(set(window) | set(shown)):
        counts = window.count(text), shown.count(text)
        if counts[0] != counts[1] and text not in different:
            different.add(text)
            print(f"FAIL: '{text}' is {counts[0]} times in the window, and {counts[1]} times in show")
            failed = True


def uncovered(ctx, state, moves, frame, step):
    """The legal moves that no click does, with any selection."""
    module = state.module
    wanted = {}
    for move in moves:
        if state.can_apply(move):
            wanted.setdefault(outcome(state, move), as_text(module.to_string(move)))
    chosen = selection(state)
    saved = dict(chosen)
    try:
        choices = selections(ctx, state)
        for number, choice in enumerate(choices):
            chosen.clear()
            chosen.update(choice)
            # a selection can change which widgets are there
            frame()
            # one of the selections in each step, since there can be many
            if number == step % len(choices):
                compare_with_show(ctx, state)
            for node in ctx.targets:
                for button in node.buttons:
                    effect = prepare(state, node, button)
                    if effect is not None:
                        wanted.pop(outcome(state, effect), None)
    finally:
        chosen.clear()
        chosen.update(saved)
        frame()
    return sorted(wanted.values())


def click(ctx, state, node, button):
    event = pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=node.rect.center, button=button)
    dispatch(ctx, state, event)


probe = os.path.join(os.path.dirname(os.path.abspath(__file__)), "show_probe.rl")
with load_program_from_args(args, optimize=True, extra_source_files=[probe]) as program:
    state = program.start()
    if options.actions:
        root = WithActionList(root, state)
        listed.extend(root.nodes[1][0].items)
    pygame.font.init()
    ctx = Context(Theme())

    players = Players(state, delay=0, seed=1) if options.chance else None

    def frame():
        while players and players.update():
            players()
        surface = pygame.Surface(window_size(root, state.state, ctx, state))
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
        compare_with_show(ctx, state)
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

    if options.coverage:
        module = state.module
        # the actions are views into the vector, which must stay alive
        everything = module.enumerate(module.AnyGameAction())
        moves = [everything.get(i).contents for i in range(everything.size())]
        state.reset()
        checked = set()
        played = 0
        while played < options.coverage and not state.is_done():
            frame()
            for missing in uncovered(ctx, state, moves, frame, played):
                if missing not in checked:
                    print(f"FAIL: no click does {missing}")
                    checked.add(missing)
                    failed = True
            legal_moves = [move for move in moves if state.can_apply(move)]
            if not legal_moves:
                break
            state.step(rng.choice(legal_moves))
            played += 1
        print(f"coverage {played}")
sys.exit(1 if failed else 0)
