"""Tests of the widgets of rlc.pygame_ui.base, which the classes that
stdlib/ui/python_classes.rl writes derive from, with values and games made
of plain Python objects."""
import os
from types import SimpleNamespace

import pytest

os.environ.setdefault("SDL_VIDEODRIVER", "dummy")
pygame = pytest.importorskip("pygame")

from rlc.pygame_ui import base
from rlc.pygame_ui.base import (
    ActionList, Button, Cell, Column, Context, Grid, Label, Layers, Row, Scatter, Styled,
    Theme, WithActionList, callback, dispatch, draw, hit, prepare, select, selected, window_size,
)


@pytest.fixture
def ctx():
    pygame.display.init()
    pygame.font.init()
    yield Context(Theme(cell_size=10, gap=2, padding=0))
    pygame.quit()


class Game:
    """A game whose actions are the strings in legal, which it records."""

    def __init__(self, legal=()):
        self.legal = set(legal)
        self.applied = []
        self.done = False

    def is_done(self):
        return self.done

    def can_apply(self, action):
        return action in self.legal

    def step(self, action):
        self.applied.append(action)


def frame(root, value, ctx, state=None):
    surface = pygame.Surface(window_size(root, value, ctx))
    draw(surface, root, value, ctx, state)
    return surface


class Square(Cell):
    faces = [("", None), ("X", "red"), ("O", (0, 0, 255))]


class Squares(Grid):
    columns = 2
    count = 4
    item = (Square, "")


def test_grid_places_cells_in_rows(ctx):
    grid = Squares(())
    frame(grid, [0, 1, 2, 0], ctx)
    assert [tuple(item.rect) for item in grid.items] == [
        (0, 0, 10, 10), (12, 0, 10, 10), (0, 12, 10, 10), (12, 12, 10, 10)]


class Text(Label):
    pass


class Stack(Column):
    children = [("first", Text, "a"), ("second", Text, "b")]


class Line(Row):
    children = [("first", Text, "a"), ("second", Text, "b")]


def test_column_and_row_stack_their_children_with_their_fields(ctx):
    value = SimpleNamespace(a="one", b="two")
    for layout, axis in ((Stack(()), 1), (Line(()), 0)):
        frame(layout, value, ctx)
        assert [part for _, part in layout.shown] == ["one", "two"]
        first, second = layout.first.rect, layout.second.rect
        assert second[axis] == first[axis] + first.size[axis] + 2


def test_cell_faces_are_indexed_by_the_value_minus_first():
    class Dice(Cell):
        faces = [("1", None), ("2", None)]
        first = 1

    assert Square(()).face(2) == ("O", (0, 0, 255))
    assert Dice(()).face(2) == ("2", None)


class Piece(Cell):
    faces = [("P", None)]
    buttons = (1, 3)

    def action(self, state, button):
        return "take" if button == 3 else None


class Pieces(Scatter):
    x, y = "x", "y"
    item = (Piece, "kind")


class Board(Layers):
    children = [("squares", Squares, "squares"), ("pieces", Pieces, "pieces")]


class Free(Square):
    buttons = (1,)

    def action(self, state, button):
        return f"place {self.indices[0]}"


class FreeSquares(Squares):
    item = (Free, "")


class Map(Board):
    children = [("squares", FreeSquares, "squares"), ("pieces", Pieces, "pieces")]


def board(pieces):
    return SimpleNamespace(squares=[0, 0, 0, 0],
                           pieces=[SimpleNamespace(x=x, y=y, kind=0) for x, y in pieces])


def test_scatter_draws_elements_on_their_squares_and_follows_removal(ctx):
    root = Board(())
    frame(root, board([(1, 0), (0, 1)]), ctx)
    assert [tuple(piece.rect) for piece, _ in root.pieces.shown] == [(12, 0, 10, 10), (0, 12, 10, 10)]
    frame(root, board([(1, 1)]), ctx)
    assert [tuple(piece.rect) for piece, _ in root.pieces.shown] == [(12, 12, 10, 10)]
    assert [type(target) for target in ctx.targets] == [Piece]


def test_a_click_reaches_the_square_under_a_piece_without_that_click(ctx):
    game = Game(["place 3", "take"])
    root = Map(())
    frame(root, board([(1, 1)]), ctx, game)
    center = root.pieces.shown[0][0].rect.center
    node, effect = hit(ctx, center, 1, game)
    assert (type(node), effect) == (Free, "place 3")
    node, effect = hit(ctx, center, 3, game)
    assert (type(node), effect) == (Piece, "take")


def test_dispatch_applies_only_legal_clicks(ctx):
    game = Game(["place 0"])
    root = Map(())
    frame(root, board([]), ctx, game)
    click = lambda i: pygame.event.Event(
        pygame.MOUSEBUTTONDOWN, pos=root.squares.items[i].rect.center, button=1)
    assert not dispatch(ctx, game, click(1))
    assert dispatch(ctx, game, click(0))
    assert game.applied == ["place 0"]
    game.done = True
    assert prepare(game, root.squares.items[0], 1) is None


def test_styled_changes_the_sizes_of_its_children(ctx):
    class Big(Styled):
        style = dict(cell_size=20, gap=0)
        children = [("grid", Squares, "")]

    root = Big(())
    assert root.measure([0, 0, 0, 0], ctx) == (40, 40)
    assert ctx.theme.cell_size == 10


def test_select_toggles_and_selected_reads_it():
    state = SimpleNamespace()
    assert selected(state, "unit") is None
    select(state, "unit", 2)()
    assert selected(state, "unit") == 2
    select(state, "unit", 3)()
    assert selected(state, "unit") == 3
    select(state, "unit", 3)()
    assert selected(state, "unit") is None


def test_callback_checks_the_precondition_before_calling():
    calls = []
    module = SimpleNamespace(
        can_put=lambda game, x: x < 2, put=lambda game, x: calls.append((game, x)))
    state = SimpleNamespace(module=module, state="game")
    assert callback(state, "put", 2) is None
    callback(state, "put", 1)()
    assert calls == [("game", 1)]


class Listed(Game):
    """A game with enumerate and to_string for the list of actions."""

    def __init__(self, legal):
        super().__init__(legal)
        self.module = SimpleNamespace(
            AnyGameAction=lambda: None,
            enumerate=lambda _: ["a", "b", "c"],
            to_string=lambda move: f"move {move}",
        )


def test_the_action_list_shows_and_applies_the_legal_actions(ctx):
    game = Listed(["a", "c"])
    root = WithActionList(Stack(()), game)
    frame(root, SimpleNamespace(a="x", b="y"), ctx, game)
    shown = [target for target in ctx.targets if isinstance(target, base.ActionItem)]
    assert [target.text for target in shown] == ["move a", "move c"]
    event = pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=shown[1].rect.center, button=1)
    assert dispatch(ctx, game, event)
    assert game.applied == ["c"]
    game.done = True
    frame(root, SimpleNamespace(a="x", b="y"), ctx, game)
    assert not [target for target in ctx.targets if isinstance(target, base.ActionItem)]


def test_the_action_list_wraps_into_columns(ctx):
    class Short(ActionList):
        rows = 2

    game = Listed(["a", "b", "c"])
    actions = Short(game)
    frame(actions, None, ctx, game)
    x = [item.rect.x for item, _ in actions.shown]
    assert x[0] == x[1] < x[2]
