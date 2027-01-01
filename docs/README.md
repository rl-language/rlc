# Rulebook documentation

Edit the published guides in [sphinx_doc](sphinx_doc/index.rst). The pictures of the [game interface guide](sphinx_doc/game-interfaces.md) are drawn from the code in it: after changing that code, run `python docs/interface_pictures.py`. See the [build instructions](sphinx_doc/building.md) to preview changes.

- **Games** — Start with the [language tour](sphinx_doc/language_tour.md), then explore [board games](sphinx_doc/board_games.md) and [UI patterns](sphinx_doc/ui_gameplay.md).
- **Reinforcement learning** — Work through the [environment tutorial](sphinx_doc/tutorial.md), then connect a [Gym-style wrapper](sphinx_doc/gym_tutorial.md).
- **Integration** — Look up [compiler tools](sphinx_doc/rlc.md), [language features](sphinx_doc/language-reference.md) and [foreign language bindings](sphinx_doc/interoperating.md).

## Design notes

These notes include proposals and historical examples. Check the [language reference](sphinx_doc/language-reference.md) for supported syntax.

- [Philosophy](philosophy.md), [rationale](rationale.md) and [project direction](where_we_are_going.md)
- [Constraint analysis](constraints_analysis.md) and [format strings](format_strings_design.md)
- [Variadic types](variadic_types.md) and [value template arguments](value_template_arguments.md)
- [Space Hulk level design](space_hulk_level_design.md)

### UI reference screenshots

Run `python docs/reference_pictures.py --rlc rlc` from the repository root
with the Python UI dependencies installed. Add `--only Grid OnClick` to
redraw just those comparisons. The scenes use the sample game in
`docs/sphinx_doc/examples/interfaces/reference.rl`. Keep the scenes in
sync with the examples and captions in `stdlib/ui/*.rl`, then regenerate
the reference pages with the `update_stdlibdoc` build target.
