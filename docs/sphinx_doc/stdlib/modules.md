| Module | Description |
| --- | --- |
| [`action`](action.md) | What is needed to play a game from the outside: listing its actions, telling which are legal, applying them, and reading them from texts and bytes |
| [`algorithms.equal`](algorithms/equal.md) | Comparing values of any type |
| [`algorithms.hash`](algorithms/hash.md) | The hashes that dictionaries find keys with |
| [`bounded_arg`](bounded_arg.md) | Integers with bounds |
| [`collections.dictionary`](collections/dictionary.md) | Values found by their key |
| [`collections.vector`](collections/vector.md) | Sequences of elements whose size can change |
| [`diagnostics`](diagnostics.md) | Errors that generators report about the program they read |
| [`entry.canvas`](entry/canvas.md) | The generator of the interface of a game for a browser, as JavaScript classes that draw on a canvas: `rlc GAME.rl --interpret=canvas -o FILE.mjs` |
| [`entry.canvas_editor`](entry/canvas_editor.md) | The canvas interface with the source positions of its rules, for an editor that opens them: `rlc GAME.rl --interpret=canvas_editor -o FILE.mjs` |
| [`entry.fuzz_bytes`](entry/fuzz_bytes.md) | The fuzz mode `bytes` |
| [`entry.fuzz_legal`](entry/fuzz_legal.md) | The fuzz mode `legal`, which is the default |
| [`entry.fuzz_ui`](entry/fuzz_ui.md) | The fuzz mode `ui` |
| [`entry.fuzzing`](entry/fuzzing.md) | What the fuzz modes of `rlc` share, which are the files `entry/fuzz_*.rl` |
| [`entry.learn`](entry/learn.md) | What Python and JavaScript need of a game, to train on it and to show it |
| [`entry.play_ui`](entry/play_ui.md) | `rlc GAME.rl --interpret=play_ui` plays a game through its interface, as text |
| [`entry.pygame`](entry/pygame.md) | The generator that `rlc-pygame` runs, which writes the interface of a game as Python classes for pygame: `rlc GAME.rl --interpret=pygame -o FILE.py` |
| [`entry.pygame_editor`](entry/pygame_editor.md) | The pygame interface with source positions for rlc-pygame --editor |
| [`entry.show`](entry/show.md) | `rlc GAME.rl --interpret=show` prints the first screen of the interface of a game as text, with what each click does |
| [`enum_utils`](enum_utils.md) | What all the enums have in common, and loops over their members |
| [`enumeration`](enumeration.md) | Listing every value of a type, as all the moves that an action allows |
| [`export`](export.md) | What a program needs to be callable from outside, said by the program itself |
| [`hidden`](hidden.md) | Values that players and networks do not see |
| [`machine_learning`](machine_learning.md) | The old name of what is now in `hidden` and `observation` |
| [`math.numeric`](math/numeric.md) | Functions on numbers |
| [`none`](none.md) | Results that can be missing |
| [`observation`](observation.md) | Turning values into the numbers that machine learning observes |
| [`python`](python.md) | Calls from Rulebook to Python, for programs that Python loads |
| [`random_action`](random_action.md) | Finds legal actions without listing all of them |
| [`range`](range.md) | Loops over numbers |
| [`rng`](rng.md) | Random numbers |
| [`serialization.print`](serialization/print.md) | Printing to the standard output |
| [`serialization.to_byte_vector`](serialization/to_byte_vector.md) | How values are written as bytes and read back |
| [`string`](string.md) | Strings, and how values are written as text and read back |
| [`ui.call_now`](ui/call_now.md) | Calls the functions that a scene names, for `ui.show` |
| [`ui.clicks`](ui/clicks.md) | Checks the clicks of the events of a widget, and writes what they do |
| [`ui.drawable`](ui/drawable.md) | What you can draw: texts, boards, pictures, buttons and animations |
| [`ui.emit_actions`](ui/emit_actions.md) | What the widgets made from actions write: buttons, and the targets of ActionSpots |
| [`ui.emit_animations`](ui/emit_animations.md) | What the widgets of animations write |
| [`ui.emit_parts`](ui/emit_parts.md) | What the widgets that arrange others write: rows and columns, fields, collections, and those that show something part of the time |
| [`ui.emit_shown`](ui/emit_shown.md) | What the widgets that show a single value write: texts, shapes and pictures |
| [`ui.emittable`](ui/emittable.md) | Goes through the scene of a game and writes a class for each distinct widget |
| [`ui.emitter`](ui/emitter.md) | The source of an interface while it is written: a class for each distinct widget, in Python for pygame or in JavaScript for a browser |
| [`ui.event`](ui/event.md) | What happens when you click something, or move the mouse over it |
| [`ui.interface`](ui/interface.md) | The source of the interface of a game, in Python for pygame or in JavaScript for a browser |
| [`ui.pending_events`](ui/pending_events.md) | Which widget takes the clicks of a rule of `simulation_events` |
| [`ui.play`](ui/play.md) | Plays a game through its interface without a window: what is on the screen, what can be done, and what a click does |
| [`ui.scene`](ui/scene.md) | Draws a game in a window or in a browser |
| [`ui.screen`](ui/screen.md) | What one player sees of a game, and what they can click |
| [`ui.screen_layout`](ui/screen_layout.md) | Where everything on the screen goes |
| [`ui.show`](ui/show.md) | Shows a game on a `Screen`: what is there, where it is, and what can be clicked |
| [`ui.signatures`](ui/signatures.md) | What the functions that a scene names take and return |
| [`ui.targets`](ui/targets.md) | What a click does now, for `ui.show` |
| [`ui.theme`](ui/theme.md) | Colors, sizes and fonts |
| [`ui.ui_value`](ui/ui_value.md) | The numbers that a click passes to an action, such as the position of the square that was clicked |
| [`ui.values`](ui/values.md) | The values that a type of the game can have, as an interface shows them and gives them to actions |
