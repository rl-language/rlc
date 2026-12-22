# Unreleased

## Arithmetic compatibility

Multiplication, division and remainder now group from left to right at the
same precedence. For example, `24 / 6 / 2` evaluates to 2. Through 0.5.1
it evaluated to 8. Write `24 / (6 / 2)` to retain that result. Check mixed
chains in random number calculations, board indexing and scoring before
replaying stored games.

## Python scripts

`State.step` raises `ValueError` on an action that is not legal, instead of
printing it and going on.

## Interfaces

New in `ui.scene`: `Wrap`, `PlacedAt`, `ActionSpotsAt`, fonts in `Style`,
and functions that take the viewer. Seats can be given to players written in
Rulebook, with `--player 1=rl:choose` or `players: { 1: "rl:choose" }`.

The arguments of an action can be classes of numbers: a click, a button and
a target of `ActionSpots` give the numbers inside them in order.
`FirstLegal` puts several clicks on one button of the mouse, and
`EveryIndex` gives the functions of a `Placed` the indices of the enclosing
collections.

`Disc` is a circle with a radius that a function returns and a child at its
center, `Filled` a rectangle, `Framed` shows any kind as a button, and
`Unmarked` hides the marks of what can be clicked. `Sizes` has the `color` of
the texts. A backend of your own needs `filled_body` and `disc_body`.

`rlc-pygame wrapper.py --ui ui.py` shows a game that was built before,
without the compiler. `rlc_add_pygame` builds these files, so its targets
only compile the game after a change.

Generators that write a `Placed` or a `Spot` of their own now give
`placed_body` and `spot_body` the code of a position instead of two names.
