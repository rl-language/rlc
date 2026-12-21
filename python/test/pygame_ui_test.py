import gc
import os
import weakref
from types import SimpleNamespace

import pytest

os.environ.setdefault("SDL_VIDEODRIVER", "dummy")
pygame = pytest.importorskip("pygame")

from rlc.pygame_ui import (
    Cell, Column, Field, Fields, Grid, Label, Layers, List, Row, Scatter, Style, Theme,
    Titled, Context, draw, names, text,
)


@pytest.fixture
def ctx():
    pygame.display.init()
    pygame.font.init()
    yield Context(Theme(cell_size=10, gap=2, padding=3))
    pygame.quit()


def slot(value):
    return SimpleNamespace(value=value)


def test_grid_places_cells_in_rows(ctx):
    grid = Grid(2, 3, lambda: Cell())
    assert grid.measure([slot(0)] * 3, ctx) == (22, 22)
    grid.place(pygame.Rect(5, 7, 22, 22))
    rects = [node.rect for _, node in grid.children]
    assert [r.topleft for r in rects] == [(5, 7), (17, 7), (5, 19)]
    assert all(r.size == (10, 10) for r in rects)


def test_column_and_row_stack_their_children(ctx):
    column = Column(Cell(), Cell())
    row = Row(Cell(), Cell(), Cell())
    assert column.measure(0, ctx) == (10, 22)
    assert row.measure(0, ctx) == (34, 10)
    row.place(pygame.Rect(0, 0, 34, 10))
    assert [node.rect.x for _, node in row.children] == [0, 12, 24]


def test_fields_give_each_child_its_field(ctx):
    seen = []
    game = SimpleNamespace(score=3, name="x")
    root = Fields({"score": Label(lambda v: seen.append(v) or str(v)), "name": Label()})
    surface = pygame.Surface((100, 100))
    draw(surface, root, game, ctx)
    assert seen[-1] == 3
    width, height = root.measure(game, ctx)
    assert height == 2 * ctx.font.get_height() + 2


def test_cell_colors_come_from_the_value(ctx):
    cell = Cell(text=lambda v: "", color=lambda v: [None, (200, 0, 0)][v.value])
    surface = pygame.Surface((30, 30))
    cell.measure(slot(1), ctx)
    cell.place(pygame.Rect(0, 0, 10, 10))
    cell.draw(surface, slot(1), ctx)
    assert surface.get_at((5, 5))[:3] == (200, 0, 0)
    cell.draw(surface, slot(0), ctx)
    assert surface.get_at((1, 1))[:3] == ctx.theme.cell


def test_text_calls_the_method_between_prefix_and_suffix():
    board = SimpleNamespace(current_player=lambda: 2)
    assert text("player ", "current_player", "!")(board) == "player 2!"
    assert text()(7) == "7"


def test_cell_of_indexes_faces_by_value(ctx):
    assert Cell.of([("", None), ("X", "red")]).text(slot(1)) == "X"
    # without texts, which would cover the small cell
    cell = Cell.of([("", None), ("", "red"), ("", (120, 150, 230))])
    surface = pygame.Surface((30, 30))
    cell.measure(slot(2), ctx)
    cell.place(pygame.Rect(0, 0, 10, 10))
    cell.draw(surface, slot(2), ctx)
    assert surface.get_at((1, 1))[:3] == (120, 150, 230)
    cell.draw(surface, slot(1), ctx)
    assert surface.get_at((1, 1))[:3] == (255, 0, 0)
    cell.draw(surface, slot(0), ctx)
    assert surface.get_at((1, 1))[:3] == ctx.theme.cell


class Pieces:
    """A vector of the game: size and get, which returns pointers."""

    def __init__(self, items):
        self.items = items

    def size(self):
        return len(self.items)

    def get(self, i):
        return SimpleNamespace(contents=self.items[i])


def test_scatter_draws_elements_on_the_squares_of_their_coordinates(ctx):
    pieces = Pieces([
        SimpleNamespace(x=slot(1), y=slot(0), kind=slot(1)),
        SimpleNamespace(x=0, y=2, kind=slot(1)),
    ])
    red = lambda v: (200, 0, 0)
    blank = lambda v: ""
    layers = Layers(
        Grid(3, 9, lambda: Cell(text=blank)),
        Scatter("x", "y", lambda: Cell(text=blank, color=red)),
    )
    surface = pygame.Surface((40, 40))
    assert layers.measure([slot(0)] * 9, ctx) == (34, 34)
    layers.place(pygame.Rect(0, 0, 34, 34))
    # each layer gets its own part of the value in a game; here the grid
    # and the pieces are drawn one after the other on the same place
    layers.children[0][1].draw(surface, [slot(0)] * 9, ctx)
    layers.children[1][1].draw(surface, pieces, ctx)
    assert surface.get_at((12 + 1, 1))[:3] == (200, 0, 0)
    assert surface.get_at((1, 24 + 1))[:3] == (200, 0, 0)
    assert surface.get_at((1, 1))[:3] == ctx.theme.cell


def test_style_changes_the_sizes_of_its_child(ctx):
    styled = Style(Grid(2, 2, lambda: Cell()), cell=4, gap=0)
    assert styled.measure([slot(0)] * 2, ctx) == (8, 4)
    kept = Style(Grid(2, 2, lambda: Cell()), cell=4)
    assert kept.measure([slot(0)] * 2, ctx) == (10, 4)
    assert Grid(2, 2, lambda: Cell()).measure([slot(0)] * 2, ctx) == (22, 10)


def test_style_releases_derived_context_when_parent_expires(ctx):
    styled = Style(Cell(), gap=0)
    parent = Context(Theme(cell_size=23))
    derived = weakref.ref(styled.context(parent))
    assert styled.measure(None, parent) == (23, 23)
    del parent
    gc.collect()
    assert derived() is None
    assert styled.measure(None, ctx) == (10, 10)


def test_list_shows_every_element_of_a_vector(ctx):
    root = List(lambda: Label())
    pieces = Pieces([1, 2, 3])
    width, height = root.measure(pieces, ctx)
    assert height == 3 * ctx.font.get_height() + 2 * 2
    assert len(root.items) == 3
    assert root.measure(Pieces([1]), ctx)[1] == ctx.font.get_height()


def test_fields_show_names_and_field_shows_one_field(ctx):
    game = SimpleNamespace(score=3, name="x")
    named = Fields({"score": Label()})
    assert named.measure(game, ctx)[0] == ctx.font.size("score: ")[0] + 2 + ctx.font.size("3")[0]
    single = Field("score", Label())
    assert single.measure(game, ctx) == ctx.font.size("3")


def test_names_and_titled_texts(ctx):
    label = Label(names(["setup", "playing"]))
    assert label.text(slot(1)) == "playing"
    titled = Titled("turn ", Label())
    assert titled.measure(4, ctx)[0] == ctx.font.size("turn ")[0] + 2 + ctx.font.size("4")[0]
