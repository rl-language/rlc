"""Plays harbor.rl through the interface in harbor_ui.rl with clicks on the
places of the map, chance and a program."""
import os
import sys


def last(state):
    """A player for rlc-pygame --player."""
    return state.legal_actions[-1]


def main():
    os.environ["SDL_VIDEODRIVER"] = "dummy"
    sys.path.insert(0, sys.argv[1])

    import pygame
    from command_line import load_program_from_args, make_rlc_argparse
    from play_ui import build_ui, only_human
    from rlc.pygame_ui import Context, Pictures, Players, Theme, dispatch, draw, window_size

    source, stdlib, includes = sys.argv[2:]
    args = make_rlc_argparse("test", description="harbor test").parse_args(
        [source, "-i", includes, "--stdlib", stdlib, "--rlc", "rlc"]
    )
    root = build_ui(args)
    with load_program_from_args(args, optimize=True) as program:
        state = program.start()
        module = program.module
        board = lambda: state.state.board
        pygame.font.init()
        contexts = {viewer: Context(Theme(), state, viewer, Pictures(includes))
                    for viewer in (0, 1, None, "all")}
        ctx = contexts[0]

        def frame(ctx=ctx):
            surface = pygame.Surface(window_size(root, state.state, ctx, state))
            draw(surface, root, state.state, ctx, state)
            return surface

        def names():
            return sorted(type(node).__name__ for node in ctx.targets)

        def spot(name, *choices):
            found = [node for node in ctx.targets
                     if type(node).__name__ == name and node.choices == choices]
            return found[0] if found else None

        def click(pos):
            event = pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=pos, button=1)
            return dispatch(ctx, state, event)

        def place(index):
            return (8 + module.place_x(state.state, index), 8 + module.place_y(state.state, index))

        # without a die there is nothing to click, and chance rolls it after
        # a delay
        assert only_human(module, {1: "random"}) == 0
        assert only_human(module, {}) is None
        # the targets are looked at only while the game waits for their action,
        # which must never hide a legal one
        waited = program.start()
        names_seen = set()
        for _ in range(40):
            if waited.is_done():
                break
            for action in waited.legal_actions:
                name = "Game" + str(action).split()[0].capitalize()
                assert waited.waits_for(name), name
                names_seen.add(name)
            assert not (waited.waits_for("GameSail") and waited.waits_for("GameRoll"))
            waited.step(waited.legal_actions[0])
        assert "GameSail" in names_seen
        assert not waited.waits_for("NoSuchAction")
        players = Players(state, delay=2, seed=1)
        frame()
        assert not ctx.targets
        players()
        players()
        assert board().phase.value == 0 and state.busy
        players()
        assert board().phase.value == 1 and not state.busy and board().die != 0

        # the same dice for the rest of the test
        state.reset()
        roll = module.GameRoll()

        def die(value):
            roll.face.value = value
            state.step(roll)
            frame()

        # only the legal places are targets: with a 1, a ship goes 125 pixels
        die(1)
        assert names() == ["PostSpot"] * 4 + ["SailSpot"] * 2 + ["WaitButton"]
        assert spot("SailSpot", 1) and spot("SailSpot", 2) and not spot("SailSpot", 7)
        assert not click(place(7)) and board().ships[0].place.value == 0
        assert spot("SailSpot", 1).rect.center == place(1)
        # the spots of two guards share a pixel, so they are side by side
        first, second = spot("PostSpot", 0, 1).rect, spot("PostSpot", 1, 1).rect
        assert first.right < second.left and first.y == second.y

        # the picture is drawn, and a ring marks a place with a ring
        surface = frame()
        water = surface.get_at((9, 9))[:3]
        assert water == (158, 196, 214)
        rect = spot("SailSpot", 1).rect
        orange = pygame.Color("orange")[:3]
        assert surface.get_at((rect.centerx, rect.top + 1))[:3] == orange
        assert surface.get_at(rect.topleft)[:3] != ctx.theme.active

        # one click gives both arguments of post
        assert click(spot("PostSpot", 1, 2).rect.center)
        assert board().guards[1].posted and board().guards[1].place.value == 2
        frame()
        assert not ctx.targets
        die(6)
        assert click(spot("PostSpot", 0, 3).rect.center)
        die(6)
        # both guards are posted, so none is left to post
        assert names() == ["SailSpot"] * 2 + ["WaitButton"]
        assert click(place(1)) and board().ships[0].place.value == 1

        # each viewer sees their own goal only
        def goals(viewer):
            frame(contexts[viewer])
            found = []
            def visit(node):
                if type(node).__name__ == "BoardShipsGoalOwnerOnly":
                    found.append(node.shown[0][1])
                for child, _ in getattr(node, "shown", ()):
                    visit(child)
            visit(root)
            return found

        assert goals(0) == [7] and goals(1) == [2] and goals(None) == [] and goals("all") == [7, 2]

        # a program sails for the second captain, while which nobody clicks
        state.reset()
        players = Players(state, {1: last}, delay=0, seed=1)
        players()
        frame()
        assert click(place(1))
        players()
        assert board().current == 1 and state.busy
        frame()
        assert not ctx.targets
        players()
        assert board().current == 0 and board().phase.value == 0
        try:
            Players(state, {-1: lambda state: None}, delay=0)()
            raise SystemExit("a program chose nothing")
        except ValueError:
            pass

        # without the pictures there are boxes
        missing = frame(Context(Theme(), state, 0, Pictures("missing directory")))
        assert missing.get_at((12, 12))[:3] == ctx.theme.cell
    print("harbor test passed")


if __name__ == "__main__":
    main()
