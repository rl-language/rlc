"""Tests of the widgets of rlc.pygame_ui.base, which the classes that
stdlib/ui/interface.rl writes derive from, with values and games made
of plain Python objects."""
import os
import shutil
from itertools import product
from types import SimpleNamespace

import pytest

os.environ.setdefault("SDL_VIDEODRIVER", "dummy")
pygame = pytest.importorskip("pygame")

from rlc.pygame_ui import base
from rlc.pygame_ui.base import (
    ActionList, Button, Column, Context, Grid, Label, Layers, Row, Scatter, Square, Switch, WithSizes,
    Theme, WithActionList, call, dispatch, draw, hit, prepare, select, selected, window_size,
)


@pytest.fixture
def ctx():
    pygame.display.init()
    pygame.font.init()
    yield Context(Theme(square_size=10, gap=2, padding=0))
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
    surface = pygame.Surface(window_size(root, value, ctx, state))
    draw(surface, root, value, ctx, state)
    return surface


class Cross(Square):
    text = "X"
    color = "red"


class Mark(Switch):
    children = [("square", Square, ""), ("square_1", Cross, "")]


class Squares(Grid):
    columns = 2
    count = 4
    item = (Mark, "")


def test_grid_places_squares_in_rows(ctx):
    grid = Squares(())
    frame(grid, [0, 1, 1, 0], ctx)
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


def test_switch_shows_the_child_of_the_value_minus_first(ctx):
    class Dice(Mark):
        first = 1

    for widget, value, name in ((Mark(()), 0, "square"), (Mark(()), 1, "square_1"), (Dice(()), 2, "square_1")):
        frame(widget, value, ctx)
        assert [child for child, _ in widget.shown] == [getattr(widget, name)]


class Piece(Square):
    text = "P"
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
    class Big(WithSizes):
        style = dict(square_size=20, gap=0)
        children = [("grid", Squares, "")]

    root = Big(())
    assert root.measure([0, 0, 0, 0], ctx) == (40, 40)
    assert ctx.theme.square_size == 10


def test_select_toggles_and_selected_reads_it():
    state = SimpleNamespace()
    assert selected(state, "unit") is None
    select(state, "unit", 2)()
    assert selected(state, "unit") == 2
    select(state, "unit", 3)()
    assert selected(state, "unit") == 3
    select(state, "unit", 3)()
    assert selected(state, "unit") is None


def test_call_checks_the_precondition_before_calling():
    calls = []
    module = SimpleNamespace(
        can_put=lambda game, x: x < 2, put=lambda game, x: calls.append((game, x)))
    state = SimpleNamespace(module=module, state="game")
    assert call(state, "put", 2) is None
    assert call(state, "put", None) is None
    assert calls == []
    call(state, "put", 1)
    assert calls == [("game", 1)]


class Listed(Game):
    """A game with enumerate and to_string for the list of actions."""

    def __init__(self, legal):
        super().__init__(legal)
        self.module = SimpleNamespace(
            wrappers={"play": ["play"]},
            signatures={"play": [Game]},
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


class First(Label):
    pass


class IsShort(base.When):
    function = "is_short"
    children = [("text", Text, "")]


class ShortOrNot(base.When):
    function = "is_short"
    children = [("text", Text, ""), ("other", type("Long", (base.Caption,), {"title": "long"}), "")]


class Several(Column):
    children = [("a", First, "a"), ("b", IsShort, "b"), ("c", First, "a")]


class Module:
    """The functions of a game, as its wrapper exposes them."""

    def __init__(self, player=lambda game: 0):
        self.get_current_player = player

    def is_short(self, value):
        return len(value) < 4


def with_module(game, **options):
    game.module = Module(**options)
    game.state = game
    game.version = 0
    return game


def test_what_shows_nothing_leaves_no_gap(ctx):
    game = with_module(Game())
    several = Several(())
    long = SimpleNamespace(a="one", b="longer")
    frame(several, long, ctx, game)
    assert [part for _, part in several.shown] == ["one", "one"]
    first, last = several.a.rect, several.c.rect
    assert last.top == first.bottom + 2
    frame(several, SimpleNamespace(a="one", b="two"), ctx, game)
    assert several.c.rect.top > last.top
    # a layout whose children show nothing shows nothing either
    assert WithSizes.measure(type("Only", (WithSizes,), {"children": [("b", IsShort, "b")]})(()), long, ctx) is None
    other = ShortOrNot(())
    frame(other, "longer", ctx, game)
    assert other.shown[0][0].text(None) == "long"


class Secret(base.OwnerOnly):
    children = [("value", Text, "value")]


def test_a_secret_is_shown_to_its_owner(ctx):
    for owner, viewer, seen in ((0, 0, True), (0, 1, False), (0, None, False), (-1, None, True), (1, "all", True)):
        ctx.viewer = viewer
        size = Secret(()).measure(SimpleNamespace(value="x", owner=owner), ctx)
        assert (size is not None) == seen


class Dot(base.Ring):
    radius = 5
    width = 2
    color = "orange"


class NumberSpot(base.Spot):
    content = (Dot, "")
    buttons = (1,)

    def position(self, state):
        return (10 + 20 * (self.choices[0] // 2), 30)

    def action(self, state, button):
        return self.choices[0]


class NumberSpots(base.Spots):
    values = [range(0, 6)]
    item = NumberSpot


class Counted(Game):
    asked = 0

    def can_apply(self, action):
        self.asked += 1
        return super().can_apply(action)

    def step(self, action):
        super().step(action)
        self.legal.discard(action)
        self.version += 1


def test_spots_are_the_legal_actions_and_asked_once_a_move(ctx):
    game = with_module(Counted([0, 1, 4]))
    spots = NumberSpots(())
    surface = pygame.Surface((100, 60))
    draw(surface, spots, None, ctx, game)
    assert [spot.choices for spot in ctx.targets] == [(0,), (1,), (4,)]
    # the first two share a pixel, so they are side by side
    assert [spot.rect.center for spot in ctx.targets] == [(4, 30), (16, 30), (50, 30)]
    # a ring has no rectangle around it
    corner = ctx.targets[2].rect.topleft
    assert surface.get_at(corner)[:3] == ctx.theme.background
    asked = game.asked
    draw(surface, spots, None, ctx, game)
    assert game.asked == asked
    event = pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=(50, 30), button=1)
    assert dispatch(ctx, game, event) and game.applied == [4]
    draw(surface, spots, None, ctx, game)
    assert [spot.choices for spot in ctx.targets] == [(0,), (1,)]
    assert ctx.targets[1].rect.center == (16, 30)


def test_players_wait_and_choose_legal_actions():
    turn = [-1]
    game = with_module(Counted(["roll", "a", "b"]), player=lambda game: turn[0])
    game.legal_actions = ["roll"]
    players = base.Players(game, {1: lambda state: "nothing"}, delay=1)
    assert game.busy
    players()
    assert game.applied == []
    players()
    assert game.applied == ["roll"]
    turn[0] = 0
    players()
    assert not game.busy
    turn[0] = 1
    players()
    with pytest.raises(ValueError, match="player 1"):
        players()


def test_pictures_are_loaded_once_and_can_be_missing(ctx, tmp_path):
    image = pygame.Surface((4, 4))
    image.fill((10, 200, 30))
    pygame.image.save(image, str(tmp_path / "card_2.png"))
    ctx.pictures = base.Pictures(tmp_path)

    class Card(base.PictureOf):
        file = "card_{}.png"
        size = (12, 8)

    surface = frame(Card(()), SimpleNamespace(value=2), ctx)
    assert surface.get_size() == (12, 8) and surface.get_at((5, 5))[:3] == (10, 200, 30)
    (tmp_path / "card_2.png").unlink()
    surface = frame(Card(()), 2, ctx)
    assert surface.get_at((5, 5))[:3] == (10, 200, 30)
    surface = frame(Card(()), 3, ctx)
    assert surface.get_at((0, 0))[:3] == ctx.theme.text


# ---- videos


class MovePieces(Game):
    """A game where a piece is selected before the place it goes to."""

    version = 0

    def __init__(self):
        super().__init__(product(range(2), range(4, 6)))
        self.state = SimpleNamespace(moves=[])
        self.state.clone = lambda: SimpleNamespace(moves=list(self.state.moves))
        self.module = SimpleNamespace(apply=lambda action, state: state.moves.append(action))

    def as_byte_vector(self):
        return repr(self.state.moves).encode()


class PickPiece(Button):
    buttons = (1,)

    def action(self, state, button):
        return select(state, "piece", self.indices[0])


class PickPlace(Button):
    buttons = (1,)

    def action(self, state, button):
        piece = selected(state, "piece")
        return None if piece is None else (piece, self.indices[0])


def test_clicks_that_make_an_action_are_found(ctx, monkeypatch):
    from rlc.pygame_ui import video

    state, places = MovePieces(), {0: (0, 0), 1: (20, 0), 4: (0, 20), 5: (20, 20)}
    nodes = [kind((index,)) for kind, index in ((PickPiece, 0), (PickPiece, 1), (PickPlace, 4), (PickPlace, 5))]
    for node in nodes:
        node.rect = pygame.Rect(places[node.indices[0]], (10, 10))

    def paint(root, ctx, state):
        ctx.targets[:] = nodes

    monkeypatch.setattr(video, "paint", paint)
    paint(None, ctx, state)
    clicks = video.find_clicks(None, ctx, state, (1, 5))
    assert [place for place, _, _ in clicks] == [(25, 5), (25, 25)]
    assert state.state.moves == [] and base.selection(state) == {}

    # with the piece already selected, one click is enough
    base.selection(state)["piece"] = 1
    assert [place for place, _, _ in video.find_clicks(None, ctx, state, (1, 5))] == [(25, 25)]
    assert [place for place, _, _ in video.find_clicks(None, ctx, state, (0, 4))] == [(5, 5), (5, 25)]
    assert video.find_clicks(None, ctx, state, (0, 9)) is None
    assert base.selection(state) == {"piece": 1}


def test_video_without_ffmpeg_is_an_error(monkeypatch):
    from rlc.pygame_ui import video

    monkeypatch.setenv("PATH", "")
    with pytest.raises(RuntimeError, match="ffmpeg"):
        video.find_ffmpeg()


def test_video_that_ffmpeg_cannot_write_is_an_error(ctx, tmp_path):
    from rlc.pygame_ui import video

    if shutil.which("ffmpeg") is None:
        pytest.skip("needs ffmpeg")
    film = video.Film(str(tmp_path / "missing" / "game.mp4"), (11, 7), 10, "black")
    assert film.canvas.get_size() == (12, 8)
    with pytest.raises(RuntimeError, match="could not write"):
        for _ in range(100):
            film.write(film.fit(pygame.Surface((30, 30))))
        film.close()
