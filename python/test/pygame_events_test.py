import os
from types import SimpleNamespace

import pytest

os.environ.setdefault("SDL_VIDEODRIVER", "dummy")
pygame = pytest.importorskip("pygame")

from rlc.pygame_ui import (
    Button, Cell, Click, Context, Grid, Interactive, Layers, List, Scatter,
    Style, Theme, dispatch, draw, run,
)
from rlc.pygame_ui.events import validate_callbacks


@pytest.fixture
def ctx():
    pygame.font.init()
    yield Context(Theme(cell_size=10, gap=2, padding=0))
    pygame.quit()


def click(x, y, button=1):
    return pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=(x, y), button=button)


def test_scatter_over_grid_and_removal(ctx):
    calls = []
    state = SimpleNamespace(
        is_done=lambda: False,
        module=SimpleNamespace(pick=lambda game, i: calls.append(i)),
        state=None,
    )
    pieces = [SimpleNamespace(x=1, y=0), SimpleNamespace(x=0, y=0)]
    surface = pygame.Surface((24, 12))

    def cell(i):
        return Interactive(Cell(text=lambda v: ""), Click(1, "pick", (i,)))

    root = Style(Layers(Grid(2, 2, cell, bindings=1),
                        Scatter("x", "y", cell, bindings=1)))
    draw(surface, root, pieces, ctx)
    assert dispatch(ctx, state, click(1, 1))
    assert not dispatch(ctx, state, click(10, 1))  # gap
    assert not dispatch(ctx, state, click(1, 1, 3))
    assert calls == [1]
    # The piece moves away. The next click must hit the underlying grid.
    pieces[1].x = 1
    draw(surface, root, pieces, ctx)
    assert dispatch(ctx, state, click(1, 1))
    assert calls == [1, 0]


def test_list_drops_stale_handlers(ctx):
    surface = pygame.Surface((200, 200))
    root = List(lambda i: Interactive(Button("pick"), Click(1, "pick", (i,))), bindings=1)
    draw(surface, root, [0, 1], ctx)
    assert [handlers[1].args for _, handlers in ctx.targets] == [(0,), (1,)]
    draw(surface, root, [], ctx)
    assert not ctx.targets


def test_reject_out_of_range_before_calling_game():
    class Pick:
        _fields_ = [("pos", object)]

    state = SimpleNamespace(is_done=lambda: False, module=SimpleNamespace(Pick=Pick))
    assert not Click(1, "Pick", (3,), ((0, 3),)).dispatch(state)
    assert not Click(1, "Pick", (-1,), ((0, 3),)).dispatch(state)


def test_callback_signature():
    module = SimpleNamespace(Game=object, wrappers={"pick": [1]},
                             signatures={1: [None, object, int]})
    validate_callbacks(module, [("pick", 1)])
    with pytest.raises(ValueError, match="missing"):
        validate_callbacks(module, [("missing", 1)])
    with pytest.raises(ValueError, match="pick"):
        validate_callbacks(module, [("pick", 2)])


def test_run_dispatches_only_one_move_per_layout(monkeypatch):
    moves = []
    state = SimpleNamespace(
        is_done=lambda: False, state=None,
        module=SimpleNamespace(play=lambda game: moves.append("click")),
    )
    root = Interactive(Button("play"), Click(1, "play", ()))
    monkeypatch.setattr(pygame.event, "get", lambda: [click(10, 10), click(10, 10)])
    run(root, lambda: None, state=state, frames=1, step=lambda: moves.append("step"))
    assert moves == ["click"]
