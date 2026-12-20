import os
from types import SimpleNamespace

import pytest

os.environ.setdefault("SDL_VIDEODRIVER", "dummy")
pygame = pytest.importorskip("pygame")

from rlc.pygame_ui import Cell, Column, Fields, Grid, Label, Row, Theme, Context, draw, text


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
    assert surface.get_at((5, 5))[:3] == ctx.theme.cell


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
