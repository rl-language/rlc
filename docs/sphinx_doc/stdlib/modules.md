| Module | Description |
| --- | --- |
| [`action`](action.md) | What is needed to play a game from the outside: listing its actions, telling which are legal, applying them, and reading them from texts and bytes |
| [`algorithms.equal`](algorithms/equal.md) | Comparing values of any type |
| [`algorithms.hash`](algorithms/hash.md) | The hashes that dictionaries find keys with |
| [`bounded_arg`](bounded_arg.md) | Integers with bounds |
| [`collections.dictionary`](collections/dictionary.md) | Values found by their key |
| [`collections.vector`](collections/vector.md) | Sequences of elements whose size can change |
| [`diagnostics`](diagnostics.md) | Errors that generators report about the program they read |
| [`enum_utils`](enum_utils.md) | What all the enums have in common, and loops over their members |
| [`enumeration`](enumeration.md) | Listing every value of a type, as all the moves that an action allows |
| [`export`](export.md) | What a program needs to be callable from outside, said by the program itself |
| [`hidden`](hidden.md) | Values that players and networks do not see |
| [`learn`](learn.md) | What Python and JavaScript need of a game, to train on it and to show it |
| [`machine_learning`](machine_learning.md) | The old name of what is now in `hidden` and `observation` |
| [`math.numeric`](math/numeric.md) | Functions on numbers |
| [`none`](none.md) | Results that can be missing |
| [`observation`](observation.md) | Turning values into the numbers that machine learning observes |
| [`python`](python.md) | Calls from Rulebook to Python, for programs that Python loads |
| [`range`](range.md) | Loops over numbers |
| [`rng`](rng.md) | Random numbers |
| [`serialization.print`](serialization/print.md) | Printing to the standard output |
| [`serialization.to_byte_vector`](serialization/to_byte_vector.md) | How values are written as bytes and read back |
| [`string`](string.md) | Strings, and how values are written as text and read back |
| [`ui.access`](ui/access.md) | Interaction state for interpreted scenes |
| [`ui.canvas_entry`](ui/canvas_entry.md) | The generator of the canvas interface (ui/interface.rl) |
| [`ui.clicks`](ui/clicks.md) | Checks the clicks of the events of a widget, and writes what they do |
| [`ui.drawable`](ui/drawable.md) | What you can draw: texts, boards, pictures, buttons and animations |
| [`ui.emit_actions`](ui/emit_actions.md) | What the widgets made from actions write: buttons, and the targets of ActionSpots |
| [`ui.emit_animations`](ui/emit_animations.md) | What the widgets of animations write |
| [`ui.emit_parts`](ui/emit_parts.md) | What the widgets that arrange others write: rows and columns, fields, collections, and those that show something part of the time |
| [`ui.emit_shown`](ui/emit_shown.md) | What the widgets that show a single value write: texts, shapes and pictures |
| [`ui.emittable`](ui/emittable.md) | Goes through the scene of a game and writes a class for each distinct widget |
| [`ui.emitter`](ui/emitter.md) | The source of an interface while it is written: a class for each distinct widget, in Python for pygame or in JavaScript for a browser |
| [`ui.event`](ui/event.md) | What happens when you click something, or move the mouse over it |
| [`ui.inspect`](ui/inspect.md) | Lists what can be clicked in the interface of a game, to test it without drawing |
| [`ui.interface`](ui/interface.md) | The source of the interface of a game, in Python for pygame or in JavaScript for a browser |
| [`ui.pygame_entry`](ui/pygame_entry.md) | The generator that rlc-pygame runs, which writes the interface of the game as Python classes for pygame (ui/interface.rl) |
| [`ui.scene`](ui/scene.md) | Draws a game in a window or in a browser |
| [`ui.signatures`](ui/signatures.md) | What the functions that a scene names take and return |
| [`ui.svg`](ui/svg.md) | SVG snapshots of interpreted scenes |
| [`ui.svg_entry`](ui/svg_entry.md) | An interpreted session for a parameterless play() action |
| [`ui.svg_layout`](ui/svg_layout.md) | Pixel layout recorded during the typed scene traversal |
| [`ui.text`](ui/text.md) | A text snapshot of a game, using the same to_scene rules as the windows |
| [`ui.theme`](ui/theme.md) | Colors, sizes and fonts |
| [`ui.ui_value`](ui/ui_value.md) | The numbers that a click passes to an action, such as the position of the square that was clicked |
| [`ui.values`](ui/values.md) | The values that a type of the game can have, as an interface shows them and gives them to actions |
