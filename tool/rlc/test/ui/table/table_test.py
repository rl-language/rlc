"""Looks at the table of table_ui.rl from each side, and plays it with the
player written in Rulebook."""
import os
import shutil
import sys
import tempfile


def main():
    os.environ["SDL_VIDEODRIVER"] = "dummy"
    sys.path.insert(0, sys.argv[1])

    import pygame
    from command_line import load_program_from_args, make_rlc_argparse
    from play_ui import build_ui
    from rlc.pygame_ui import (
        Context, Pictures, Players, Theme, as_text, draw, rulebook_player, window_size,
    )
    from rlc.pygame_ui.base import Caption, Label, Spot, Wrap

    source, stdlib = sys.argv[2:]
    args = make_rlc_argparse("test", description="table test").parse_args(
        [source, "--stdlib", stdlib, "--rlc", "rlc"]
    )
    root = build_ui(args)
    pygame.font.init()
    assets = tempfile.mkdtemp()
    shutil.copy(os.path.join(os.path.dirname(pygame.__file__), pygame.font.get_default_font()),
                os.path.join(assets, "font.ttf"))

    def shown(node):
        """The widgets drawn, and what each shows."""
        for child, value in getattr(node, "shown", ()):
            yield child, value
            yield from shown(child)

    with load_program_from_args(args, optimize=True) as program:
        state = program.start()
        module = program.module

        def frame(viewer):
            ctx = Context(Theme(), state, viewer, Pictures(assets))
            surface = pygame.Surface(window_size(root, state.state, ctx, state))
            draw(surface, root, state.state, ctx, state)
            return ctx

        def texts(kind=Label):
            return [(node.text(value), node.rect) for node, value in shown(root)
                    if isinstance(node, kind)]

        def seats():
            return [(text, rect.centery - 8) for text, rect in texts(Caption)
                    if text in ("you", "other")]

        # each player sits at the bottom of what they see, and the targets
        # follow, although nobody moved between the frames
        spots = {}
        for viewer, expected, turn in [
            (0, [("you", 170), ("other", 30)], "your turn"),
            (1, [("other", 30), ("you", 170)], "wait"),
            (None, [("other", 170), ("other", 30)], "wait"),
            ("all", [("other", 170), ("other", 30)], "everyone looks"),
        ]:
            ctx = frame(viewer)
            assert seats() == expected, (viewer, seats())
            assert turn in [text for text, _ in texts()], viewer
            spots[viewer] = [node.rect.centerx - 8 for node in ctx.targets if isinstance(node, Spot)]
        assert spots[0] == [55, 100, 145] and spots[1] == [145, 100, 55], spots

        # the font of the turn is that of the file, and bold
        style = dict(font_size=30, font_face="font.ttf", bold=True)
        ctx = frame(0)
        assert ctx.styles, "the style is not used"
        styled = ctx.restyled(style)
        assert styled.font.get_bold() and not ctx.font.get_bold()
        file = pygame.font.Font(os.path.join(assets, "font.ttf"), 21)
        file.set_bold(True)
        assert styled.font.size("your turn") == file.size("your turn")
        # one that is missing is that of pygame
        missing = ctx.restyled(dict(font_size=30, font_face="nowhere.ttf"))
        assert missing.font.size("your turn") == pygame.font.Font(None, 30).size("your turn")
        assert ctx.restyled(dict(font_face="No Such Font")).font.size("a") == ctx.font.size("a")

        # the list continues on more lines, and so do the buttons
        for _ in range(9):
            state.step(next(a for a in state.legal_actions if "count: 1" in as_text(module.to_string(a))))
        frame(0)
        hand, buttons = [node for node, _ in shown(root) if isinstance(node, Wrap)]
        assert len(hand.shown) == 10
        for wrap in (hand, buttons):
            rows = {}
            for child, _ in wrap.shown:
                assert wrap.rect.contains(child.rect)
                rows.setdefault(child.rect.y, []).append(child.rect)
            assert len(rows) > 1 and wrap.rect.width <= wrap.width, (rows, wrap.rect)
            for row in rows.values():
                assert all(a.right + 6 == b.left for a, b in zip(row, row[1:])), row

        # the player written in Rulebook leaves a multiple of four, plays a
        # copy, and chooses the same with the same seed
        def match(seed):
            state.reset()
            seats = {seat: rulebook_player(module, "choose", seed) for seat in (0, 1)}
            players = Players(state, seats, delay=0)
            left = [state.state.tokens]
            while not state.is_done():
                players()
                assert left[-1] - state.state.tokens in (1, 2, 3), left
                left.append(state.state.tokens)
            assert all(b % 4 == 0 for a, b in zip(left, left[1:]) if a % 4), left
            return left

        assert match(1) == match(1)
        assert len({tuple(match(seed)) for seed in range(8)}) > 1
        for name in ("counted", "nothing"):
            try:
                rulebook_player(module, name)
            except ValueError as error:
                assert f"{name}(Game game, Int player, Int random)" in str(error)
            else:
                assert False, name


if __name__ == "__main__":
    main()
