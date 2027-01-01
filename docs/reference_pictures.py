"""Rebuild the UI standard library comparisons with the pygame renderer.

Run python docs/reference_pictures.py --rlc rlc from the repository root.
A pair isolates the widget in a small scene, or shows the same scene on
both sides of an interaction. The game and art are in examples/interfaces.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory

from interface_pictures import (
    EXAMPLES,
    PICTURES,
    ROOT,
    SCENES,
    act,
    click,
    mouse,
    play,
    rest,
    wait,
    zoom,
)

OUT = PICTURES / "reference"
pairs = {}


def pair(names, before, after):
    for name in names.split():
        pairs[name] = (before, after)


def scene(widget, rules="", steps=(), viewer=None):
    code = f"import reference\nmap to_scene:\n    Game -> {widget}\n{rules}\n"
    return code, steps, viewer


turn = "Field<Game.turn>"
score = "Field<Game.score>"
title = 'Field<Game.turn, Label<Text{prefix: "Turn "}>>'
board = "Field<Game.board, Grid2D>"
cells = """    Game.board[Int][Int] -> Switch<Square<Style{}>, Square<Style{text: "X", color: red}>, Square<Style{text: "O", color: blue}>>"""
mark = """map simulation_events:
    for<X, Y> Game.board[Y][X] -> OnClick<GameMark, X, Y>"""
units = "Field<Game.units, Grid<3, Framed<Field<Unit.health>>>>"
values = "Field<Game.units, List<Field<Unit.health>>>"
buttons = 'Button<"Wait", OnClick<GameWait>>'
actions = "ActionButtons<GameEndMove, GamePaint>"
legal = "LegalButtons<GameEndMove, GamePaint>"
sea = 'Picture<"map.png", 260, 160>'
field = "Filled<Rectangle{width: 120, height: 120, color: Rgb{r: 215, g: 233, b: 242}}>"
ships = 'Field<Game.units, PlacedAt<unit_at, Field<Unit.color, PictureOf<"ship_{}.png", 36, 36>>>>'
players = "Field<Game.players, Grid<2, Fields<>>>"
plain = scene(turn)
tiles = scene(board, cells)
money = scene(score)

pair("Text", plain, scene('Field<Game.turn, Label<Text{prefix: "Turn ", suffix: " of 10"}>>'))
pair(
    "Label",
    scene(f"Column<{turn}, Computed<unit_count, Label<Text{{}}>>>"),
    scene(f'Column<{title}, Computed<unit_count, Label<Text{{suffix: " units"}}>>>'),
)
pair("Paragraph", scene("Field<Game.story>"), scene("Field<Game.story, Paragraph<220>>"))
pair("EnumLabel", scene("Field<Game.card>"), scene("Field<Game.color, EnumLabel>"))
square = 'Square<Style{text: "X", color: red}>'
pair("Style", scene(f"Row<Square<Style{{}}>, {turn}>"), scene(f"Row<{square}, {turn}>"))
pair("Square", plain, scene(f"Row<{square}, {turn}>"))
pair("Caption", tiles, scene(f'Column<Caption<"My game">, {board}>', cells))
pair(
    "Unseen",
    scene("Field<Game.units, List<NamedFields<Unit.id, Unit.health>>>"),
    scene("Field<Game.units, List<NamedFields<Unit.id, Unit.health>>>", "    Unit.id -> Unseen"),
)
pair(
    "Circle",
    scene("Ring<Circle{radius: 20, color: red}>"),
    scene("Row<Ring<Circle{radius: 20, color: red}>, Ring<Circle{radius: 20, width: 4, color: red}>>"),
)
pair("Ring", plain, scene(f"Row<Ring<Circle{{radius: 20, width: 4, color: orange}}>, {turn}>"))
rect = "Filled<Rectangle{width: 90, height: 40, color: green}>"
pair("Rectangle", scene("Filled<Rectangle{width: 40, height: 40, color: green}>"), scene(rect))
pair(
    "Filled",
    tiles,
    scene(f"Layers<Filled<Rectangle{{width: 260, height: 240, color: green}}>, {board}>", cells),
)
pair("Picture", scene(f"Layers<{field}, {ships}>"), scene(f"Layers<{sea}, {ships}>"))
pair("PictureOf", scene("Field<Game.card>"), scene('Field<Game.card, PictureOf<"ship_{}.png", 60, 60>>'))
pair("Field", scene(f"Column<{board}, {turn}, {score}>", cells), scene(f"Column<{board}, {title}>", cells))
pair(
    "NamedFields",
    scene("NamedFields<Game.turn, Game.score, Game.coins>"),
    scene("NamedFields<Game.turn, Game.score>"),
)
pair(
    "Unnamed",
    scene("NamedFields<Game.board, Game.score>", cells + "\n    Game.board -> Grid2D"),
    scene(f"Column<{board}, {score}>", cells),
)
pair("Fields", scene("Field<Game.players, Grid<2, Unnamed>>"), scene(players))
pair(
    "When",
    scene('When<is_last, Caption<"Last turn">, Field<Game.turn>>'),
    scene('When<is_last, Caption<"Last turn">, Field<Game.turn>>', steps=[act("GameWait")] * 3),
)
pair("Switch", scene(board), tiles)
pair(
    "CurrentValue",
    scene('Caption<"Unit">'),
    scene(
        "Field<Game.target, Framed<CurrentValue>>",
        '    Unit -> Picture<"ship_0.png", 40, 40>\n    Door -> Caption<"Door">',
    ),
)
pair("Computed", scene(title), scene('Computed<turns_left, Label<Text{suffix: " turns left"}>>'))
select = 'map simulation_events:\n    for<I> Game.units[I] -> OnClick<Select<"unit">, I>'
inspect = f'Column<{units}, ComputedFor<health_of, Label<Text{{prefix: "Health "}}>, Selected<"unit">>>'
pair("ComputedFor", scene(inspect, select), scene(inspect, select, [click(1)]))
pair(
    "Disc",
    scene(values),
    scene("Field<Game.units, List<Disc<size_of, Circle{color: blue}, Field<Unit.health>>>>"),
)
pair(
    "Tinted rgb_function",
    scene(values),
    scene(
        "Field<Game.units, List<Tinted<owner_color, Row<Ring<Circle{radius: 20, color: tint}>, WithSizes<Sizes{color: tint}, Field<Unit.health>>>>>>"
    ),
)
pair("Polygon Stroke", scene(field), scene(f"Layers<{field}, Polygon<shore, Stroke{{color: blue}}>>"))
hidden = 'Field<Game.secret, OwnerOnly<Field<HiddenInformation<Card>.value, Field<Card.kind, PictureOf<"ship_{}.png", 60, 60>>>, Caption<"a card">>>'
pair("OwnerOnly", scene(hidden, viewer=1), scene(hidden, viewer=0))
pair(
    "Column",
    scene(f"Row<{board}, {score}>", cells),
    scene(f'Column<Caption<"My game">, {board}, {score}>', cells),
)
pair("Row", scene(f"Column<{board}, {score}>", cells), scene(f"Row<{board}, {score}>", cells))
pair(
    "Wrap", scene("LegalButtons<GameWait, GamePaint>"), scene("Wrap<150, LegalButtons<GameWait, GamePaint>>")
)
pair("Layers", scene(f"Column<{sea}, {score}>"), scene(f"Layers<{sea}, {score}>"))
pair("Grid", scene("Field<Game.hand>"), scene("Field<Game.hand, Grid<3, Label<Text{}>>>"))
pair("Grid2D", scene("Field<Game.board, Grid<3>>"), scene(board))
pair("List scene_element", scene(units), scene(values))
pair(
    "Scatter",
    tiles,
    scene(f"Layers<{board}, Field<Game.units, Scatter<Unit.x, Unit.y, Field<Unit.health>>>>", cells),
)
for name, functions in [("Placed", "unit_x, unit_y"), ("PlacedAt", "unit_at")]:
    pair(
        name, scene(sea), scene(f"Layers<{sea}, Field<Game.units, {name}<{functions}, Field<Unit.health>>>>")
    )
coin = "Row<Ring<Circle{radius: 20, color: yellow}>, Field<Game.coins>>"
pair("Centered Lined", scene(coin), scene(f"Centered<{coin}>"))
stack = "PlacedAt<unit_at, Field<Unit.health>>"
pair(
    "Stacked Placement",
    scene(f"Layers<{field}, Field<Game.units, {stack}>>", steps=[act("GameStack")]),
    scene(f"Layers<{field}, Field<Game.units, Stacked<{stack}>>>", steps=[act("GameStack")]),
)
pair(
    "EveryIndex",
    scene("Field<Game.players, List<Field<Player.cards>>>"),
    scene(
        f"Layers<{field}, Field<Game.players, List<Field<Player.cards, EveryIndex<PlacedAt<card_at, Label<Text{{}}>>>>>>>"
    ),
)
glide = f'Layers<{sea}, Field<Game.units, Glides<300, PlacedAt<unit_at, Field<Unit.color, PictureOf<"ship_{{}}.png", 36, 36>>>>>>'
pair("Glides Movable", scene(glide), scene(glide, steps=[act("GameMove"), wait(150)]))
pair("Titled", plain, scene(f'Titled<"Turn ", {turn}>'))
pair("Boxed Area", money, scene(f"Boxed<Area{{padding: 10, radius: 8, color: yellow}}, {score}>"))
pair("WithSizes Weight", money, scene(f"WithSizes<Sizes{{font: 44, weight: bold}}, {score}>"))
pair(
    "WithButtons",
    scene(buttons),
    scene(f"WithButtons<Buttons{{color: orange, fade: red, radius: 12, shadow: 6}}, {buttons}>"),
)
pair("Framed", money, scene(f"WithEvents<Framed<{score}>, OnClick<GameWait>>"))
pair("Unmarked", scene(board, cells + "\n" + mark), scene(f"Unmarked<{board}>", cells + "\n" + mark))
menu = 'InputBlocking<Boxed<Area{width: 160, height: 100, color: white}, Caption<"Trade">>>'
pair(
    "InputBlocking", scene(board, cells + "\n" + mark), scene(f"Layers<{board}, {menu}>", cells + "\n" + mark)
)
tip = f'Layers<{units}, Tooltip<"looked", ComputedFor<health_of, Label<Text{{}}>, Selected<"looked">>>>'
hover = 'map simulation_events:\n    for<I> Game.units[I] -> OnHover<Select<"looked">, I>'
pair("Tooltip OnHover", scene(tip, hover), scene(tip, hover, [mouse(0)]))
look = 'Field<Card.kind, PictureOf<"ship_{}.png", 48, 48>>'
details = f'Layers<{sea}, Field<Game.offer, WithTooltip<{look}, Column<Scaled<200, {look}>, Titled<"Price ", Field<Card.price>>>>>>'
pair("WithTooltip", scene(details), scene(details, steps=[rest(0)]))
pair("Scaled", scene(f"Row<{sea}, {sea}>"), scene(f"Row<{sea}, Scaled<50, {sea}>>"))
pair(
    "Viewport View",
    scene(sea),
    scene(f"Viewport<View{{width: 160, height: 110}}, {sea}>", steps=[zoom(85, 55, 1.8)]),
)
pair("Button", tiles, scene(f'Column<{board}, Button<"I am done", OnClick<GameWait>>>', cells))
ring = "Ring<Circle{radius: 20, color: red}>"
pair("WithEvents Event events_function", scene(ring), scene(f"WithEvents<{ring}, OnClick<GameWait>>"))
pair("ActionButtons", tiles, scene(f"Column<{board}, {actions}>", cells))
pair("LegalButtons", scene(f"Column<{board}, {actions}>", cells), scene(f"Column<{board}, {legal}>", cells))
for name, functions in [("ActionSpots", "square_x, square_y"), ("ActionSpotsAt", "square_at")]:
    pair(
        name,
        scene(field),
        scene(f"Layers<{field}, {name}<GameMark, {functions}, Ring<Circle{{radius: 16, width: 4}}>>>"),
    )
pair(
    "ActionTitle",
    scene("ActionButtons<GameEndMove>"),
    scene(
        "ActionButtons<GameEndMove>",
        'map button_content:\n    GameEndMove -> Row<Picture<"ship_0.png", 20, 20>, ActionTitle>',
    ),
)
pair(
    "button_content",
    scene("ActionButtons<GameWait, GamePaint>"),
    scene(
        "ActionButtons<GameWait, GamePaint>",
        'map button_content:\n    GameWait -> Caption<"Stay in the harbor">\n    GamePaint -> Row<Caption<"Use">, Field<GamePaint.color>>',
    ),
)

pair("to_scene", scene(f"Column<{turn}, {board}>", cells), scene(f"Column<{title}, {board}>", cells))
pair("scene", scene(board), scene(board, cells + "\n" + mark))
pair(
    "OnClick PathIndex simulation_events",
    scene(board, cells + "\n" + mark),
    scene(board, cells + "\n" + mark, [click(2)]),
)
pair(
    "Clickable",
    money,
    scene('Field<Game.score, WithEvents<Label<Text{prefix: "Score "}>, OnClick<GameWait>>>'),
)
pair(
    "Drawable",
    scene(values),
    scene("Field<Game.units, List<Boxed<Area{padding: 5, color: green}, Field<Unit.health>>>>"),
)
pair("Select Selected NamesSelection", scene(units, select), scene(units, select, [click(1)]))
pair(
    "OnRightClick",
    scene(units, select),
    scene(
        units,
        select.replace(
            'OnClick<Select<"unit">, I>',
            'Events<OnClick<Select<"unit">, I>, OnRightClick<GameShoot, Selected<"unit">, I>>',
        ),
        [click(0), click(1, 3)],
    ),
)
pair(
    "Events",
    scene(units, select),
    scene(
        units,
        select.replace(
            'OnClick<Select<"unit">, I>',
            'Events<OnClick<Select<"unit">, I>, OnRightClick<GameHeal, I, Constant<1>>>',
        ),
        [click(0), click(1, 3)],
    ),
)


def effect(names, event, widget=units, index=0):
    rule = f"map simulation_events:\n    for<I> Game.units[I] -> {event}"
    pair(names, scene(widget, rule), scene(widget, rule, [click(index)]))


effect("FirstLegal", 'FirstLegal<OnClick<GameShoot, Selected<"unit">, I>, OnClick<GameHeal, I, Constant<1>>>')
effect("ActionFrom", "OnClick<ActionFrom<heal_fully>, I>")
effect("Constant", "OnClick<GameHeal, I, Constant<1>>", index=2)
effect("Call", "OnClick<GameHeal, I, Call<missing_health, I>>", index=1)
effect("UIValue", "OnClick<GameHeal, I, Add<Constant<1>, Constant<1>>>")
picked = f'Column<{units}, Titled<"Picked ", Field<Game.picked>>>'
effect("Get", "OnClick<GamePick, Get<I, Unit.id>>", picked, 1)
effect("Add", "OnClick<GamePick, Add<I, Constant<1>>>", picked, 1)
heal = f"Column<{units}, ActionButtons<GameHeal>>"
how = select + '\nmap argument:\n    GameHeal.unit -> Selected<"unit">\n    GameHeal.amount -> Constant<1>'
pair("argument", scene(heal, how), scene(heal, how, [click(1)]))
paint = "ActionButtons<GamePaint>"
pair("OwnValue", scene(paint, "map argument:\n    GamePaint.color -> Constant<0>"), scene(paint))
pair(
    "Titles value_titles",
    scene(paint),
    scene(paint, 'map value_titles:\n    GamePaint.color -> Titles<["warm", "cold"]>'),
)

pair(
    "Rgb Color",
    scene(rect),
    scene("Filled<Rectangle{width: 90, height: 40, color: Rgb{r: 47, g: 56, b: 73}}>"),
)
pair("Palette", scene(ring), scene("Ring<Circle{radius: 20, color: blue}>"))
pair("Sizes Size", money, scene(f"WithSizes<Sizes{{font: 32}}, {score}>"))
pair(
    "Inherit",
    scene(f"WithSizes<Sizes{{font: 44}}, {score}>"),
    scene(f"WithSizes<Sizes{{font: 44}}, WithSizes<Sizes{{color: blue}}, {score}>>"),
)
pair(
    "Buttons",
    scene(buttons),
    scene(f"WithButtons<Buttons{{color: orange, radius: 12, shadow: 6}}, {buttons}>"),
)
theme = "map to_theme:\n    Game -> Theme<Colors{background: black, text: white}>"
pair(
    "Colors Theme to_theme",
    scene(f"Column<{title}, {board}>", cells),
    scene(f"Column<{title}, {board}>", cells + "\n" + theme),
)
pair(
    "Boxed2",
    scene('Row<Unseen, Square<Style{text: "X"}>>'),
    scene('Row<Boxed<Area{width: 60, height: 60, border: gray}, Unseen>, Square<Style{text: "X"}>>'),
)

bullet = "Lasts<400, Travels<Shot.start, Shot.end, Ring<Circle{radius: 4, color: yellow}>>>"
blast = "Lasts<250, Expands<Shot.end, Circle{radius: 20, width: 3, color: orange}>>"


def motion(names, widget, start, end):
    layer = f"Layers<{sea}, {ships}, Animation<GameShoot, shot>>"

    def frame(ms):
        return scene(layer, f"    Shot -> {widget}", [act("GameShoot", unit=0, target=1), wait(ms)])

    pair(names, frame(start), frame(end))


motion("Animation animated_value", f"Layers<{bullet}, Delayed<400, {blast}>>", 180, 600)
motion("Lasts", bullet, 200, 410)
motion("Delayed", f"Layers<{bullet}, Delayed<400, {blast}>>", 320, 570)
motion("Travels", 'Lasts<400, Travels<Shot.start, Shot.end, Picture<"ship_1.png", 30, 30>>>', 50, 300)
motion("Rises", 'Lasts<800, Rises<Shot.end, 30, Caption<"Hit!">>>', 0, 740)
motion("Follows", "Lasts<600, Follows<falls, Ring<Circle{radius: 6}>>>", 40, 540)
motion("Expands", blast, 50, 240)


pair(
    "emitter",
    scene("Ring<Circle{radius: 10, color: orange}>"),
    scene("Ring<Circle{radius: 20, color: orange}>"),
)
pair("show", scene(f"Row<{board}, {score}>", cells), scene(f"Column<{board}, {score}>", cells))
pair("show2", tiles, scene(board, cells + "\n" + mark))
pair(
    "Showable",
    plain,
    scene(
        "Layers<Filled<Rectangle{width: 120, height: 12, color: gray}>, Filled<Rectangle{width: 84, height: 12, color: green}>>"
    ),
)
pair(
    "SaysWhatNeedsNoClick",
    scene('Row<Button<"Wait", OnClick<GameWait>>, Button<"Skip to end", OnClick<GameEndMove>>>'),
    scene(buttons),
)
pair(
    "EqualLines",
    scene("Row<Square<Style{}>, Square<Style{}>, Square<Style{}>>"),
    scene('Row<Square<Style{}>, Square<Style{text: "X", color: red}>, Square<Style{}>>'),
)


def render(args):
    import pygame
    from command_line import load_program_from_args, make_rlc_argparse
    from rlc import generate, load_generated_module

    path = EXAMPLES / "reference.rl"
    options = make_rlc_argparse("pictures", description="").parse_args(
        [str(path), "--rlc", args.rlc, "--stdlib", str(ROOT / "stdlib")]
    )
    chosen = args.only or list(pairs)
    sources = list(dict.fromkeys(side[0] for name in chosen for side in pairs[name]))
    with TemporaryDirectory() as directory:

        def compile_scene(item):
            i, code = item
            source = Path(directory) / f"view{i}.rl"
            source.write_text(code)
            output = source.with_suffix(".py")
            generate(
                [source],
                "pygame",
                rlc_compiler=args.rlc,
                rlc_includes=[EXAMPLES],
                stdlib=options.stdlib,
                output=output,
            )
            return load_generated_module(source.stem, output)

        with ThreadPoolExecutor(2) as pool:
            jobs = pool.map(compile_scene, enumerate(sources))
            program = load_program_from_args(options)
            modules = dict(zip(sources, jobs))
        OUT.mkdir(parents=True, exist_ok=True)
        for name in chosen:
            for label, (code, steps, viewer) in zip(("before", "after"), pairs[name]):
                key = f"{name}_{label}"
                SCENES[key] = steps
                surface, _ = play(key, modules[code], program, viewer)
                pygame.image.save(surface, str(OUT / f"{key}.png"))
        print(f"{2 * len(chosen)} pictures drawn")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rlc", default="rlc")
    parser.add_argument("--only", nargs="+", choices=pairs)
    render(parser.parse_args())
