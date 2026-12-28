# What one player sees of a game, as text, and what they can click.
#
# `ui.show` fills a `Screen` from the rules of `to_scene`, without a window. In a
# program that adds `ui/screen_entry.rl`, `show_ui` prints the first screen and
# `play_ui` plays the game from the keyboard.

import string
import serialization.print
import collections.vector

# One thing on the screen that can be clicked. A widget that takes both buttons
# of the mouse has two. `A` is a type that holds any action of the game, as
# `AnyGameAction`.
#
# In tic-tac-toe, the second square of the board has the `place`
# `Game.board.slots[0][1]` and the `action` `GameMark {x: 1, y: 0}`. When it has a
# mark already, `legal` is false.
cls<A> ClickTarget:
    # the part of the game that the widget shows
    String place
    # the file, line and column of the rule that makes it clickable
    String rule
    # 1 for the left button, 3 for the right one, and 0 for the mouse over it
    Int button
    Bool legal
    # what the click does, as text
    String effect
    # the type of the action, or `Select<"unit">`
    String makes
    A action
    # for a `Select`, its name and the value that it selects. Such a click has no
    # action
    String selects
    Int value

    # Whether a click plays an action, and does not only select.
    fun plays() -> Bool:
        return self.legal and self.selects.size() == 0

# What is selected under a name, with a `Select`.
cls Selection:
    String name
    Int value

# A field of an element of a list, for `Get`.
cls ElementNumber:
    String field
    Int number

# A number that a rule gives now. It is not `known` when nothing is selected, for
# example. It is `own` for `OwnValue`, which stands for each value of an argument.
cls GivenNumber:
    Bool known
    Bool own
    Int number

# Returns a number that is known.
fun known_number(Int number) -> GivenNumber:
    let given : GivenNumber
    given.known = true
    given.number = number
    return given

# A text that takes long to write, kept by the name that it was written from.
cls ShortName:
    String full
    String short

# The interface as the player `viewer` sees it. -1 is somebody who only sees what
# everyone knows, and -2 sees everything.
cls<A> Screen:
    Int viewer
    # a line for each widget, with what is inside of it below
    String text
    Vector<ClickTarget<A>> targets
    Vector<Selection> selections

    # how many lines there are, and the last one without its place and its end
    Int lines
    String last_place
    String last_content
    String last_rule
    # Whether only the targets are needed, without any text. It is faster.
    Bool silent
    Vector<ShortName> names

    # The rest is where `show` is now: the elements around the widget, with
    # their positions and their fields, the outermost first.
    Vector<Int> indices
    Vector<Vector<ElementNumber>> elements
    Int depth
    # what the next line starts with: the part of the game, and the widgets
    # around the one that it is about
    String label
    String around
    # what it ends with
    String note
    # the part of the game that is being shown, and the rule that says how
    String place
    String rule
    # whether the next line is the first of its rule
    Bool rule_starts
    # the rules of simulation_events that wait for a widget
    Vector<String> event_rules
    # whether it is beside the mouse, where nothing can be clicked
    Bool beside
    Bool every_index
    Bool is_over

    fun init():
        self.viewer = -1
        self.text.init()
        self.targets.init()
        self.selections.init()
        self.names.init()
        self.last_place.init()
        self.last_content.init()
        self.last_rule.init()
        self.lines = 0
        self.silent = false
        self.indices.init()
        self.elements.init()
        self.label.init()
        self.note.init()
        self.around.init()
        self.place.init()
        self.rule.init()
        self.event_rules.init()
        self.depth = 0
        self.beside = false
        self.every_index = false
        self.is_over = false
        self.rule_starts = false

    # Forgets what is shown, and keeps the viewer and what is selected.
    fun clear():
        self.text = ""s
        self.targets.clear()
        self.indices.clear()
        self.elements.clear()
        self.start_line()
        self.event_rules.clear()
        self.depth = 0
        self.beside = false
        self.every_index = false

    # Forgets what the next line starts and ends with.
    fun start_line():
        self.label = ""s
        self.around = ""s
        self.note = ""s
        self.rule_starts = false

    # Writes the place that the next line is about: slots, or [0].captain when both
    # are on the same line.
    fun add_label(String step):
        if self.silent:
            return
        if self.label.size() != 0 and step.get(0) != '[':
            self.label.append(".")
        self.label.append(step)

    # Writes a line for a widget.
    fun line(String content):
        if self.silent:
            return
        let i = 0
        while i < self.depth:
            self.text.append("  ")
            i = i + 1
        if self.label.size() != 0:
            self.text.append(self.label)
            self.text.append(": ")
        self.text.append(self.around)
        self.text.append(content)
        self.lines = self.lines + 1
        self.last_place = self.label
        self.last_content = self.around
        self.last_content.append(content)
        self.last_rule = ""s
        if self.rule_starts and self.rule.size() != 0:
            self.last_rule = self.rule
            self.add_note("("s + self.rule + ")"s)
        if self.note.size() != 0:
            self.text.append("    ")
            self.text.append(self.note)
        self.text.append("\n")
        self.start_line()

    # Writes a widget before the one inside of it, on the same line.
    fun write_around(String content):
        if self.silent:
            return
        self.around.append(content)
        self.around.append(" > ")

    # Adds to the end of the next line.
    fun add_note(String content):
        if self.silent:
            return
        if self.note.size() != 0:
            self.note.append("  ")
        self.note.append(content)

    # The position in `names` of a text, or -1.
    fun find_name(String full) -> Int:
        let i = 0
        while i < self.names.size():
            if self.names.get(i).full == full:
                return i
            i = i + 1
        return -1

    # Keeps a short text for a long one.
    fun keep_name(String full, String short) -> String:
        let made : ShortName
        made.full = full
        made.short = short
        self.names.append(made)
        return short

    # The position in `selections` of a name, or -1.
    fun find_selection(String name) -> Int:
        let i = 0
        while i < self.selections.size():
            if self.selections.get(i).name == name:
                return i
            i = i + 1
        return -1

    # What is selected under a name. It is not known when nothing is.
    fun selected(String name) -> GivenNumber:
        let i = self.find_selection(name)
        if i != -1:
            return known_number(self.selections.get(i).value)
        let nothing : GivenNumber
        return nothing

    # Selects a value.
    fun select(String name, Int value):
        let i = self.find_selection(name)
        if i != -1:
            self.selections.get(i).value = value
            return
        let made : Selection
        made.name = name
        made.value = value
        self.selections.append(made)

    # Does what a target that selects does. A click on what is selected already
    # forgets it. The mouse over a widget does not.
    fun click_selection(ClickTarget<A> target):
        let i = self.find_selection(target.selects)
        if i != -1 and target.button != 0:
            if self.selections.get(i).value == target.value:
                self.selections.erase(i)
                return
        self.select(target.selects, target.value)

    # Forgets the text and the targets after some point, for a widget that shows
    # nothing.
    fun forget_after(Int text_size, Int targets_size):
        self.text.drop_back(self.text.size() - text_size)
        self.targets.drop_back(self.targets.size() - targets_size)
        self.start_line()

# Elements of a list that are one after the other and look the same, where nothing
# is legal. They take a single line:
#
#     [0..12]: Switch > Square gray    targets 0..12 (not legal)
cls EqualItems:
    String content
    String rule
    Int first
    Int last
    # where the text and the targets of the first one start
    Int text_start
    Int targets_start

    fun init():
        self.content.init()
        self.rule.init()
        self.first = 0
        self.last = -1
        self.text_start = 0
        self.targets_start = 0

    # Looks at the element that was just written at a position, and removes its
    # line when it is as those before.
    fun<A> add(Screen<A> screen, Int position, Int lines, Int text_start, Int targets_start):
        let is_plain = screen.lines == lines + 1 and screen.last_place == "["s + to_string(position) + "]"s
        let i = targets_start
        while i < screen.targets.size():
            if screen.targets.get(i).legal:
                is_plain = false
            i = i + 1
        if is_plain and self.last == position - 1 and self.last != -1 and self.content == screen.last_content:
            screen.text.drop_back(screen.text.size() - text_start)
            self.last = position
            return
        # finishing the line of those before writes a line too
        let content = screen.last_content
        let rule = screen.last_rule
        let end = text_start
        if self.last > self.first:
            # the line of this one is after the line to change
            let written : String
            let j = text_start
            while j < screen.text.size():
                written.append(screen.text.get(j))
                j = j + 1
            screen.text.drop_back(screen.text.size() - text_start)
            self.finish(screen, targets_start)
            end = screen.text.size()
            screen.text.append(written)
        self.last = -1
        if is_plain:
            self.content = content
            self.rule = rule
            self.first = position
            self.last = position
            self.text_start = end
            self.targets_start = targets_start

    # Writes again the line of the elements, if they are more than one.
    # `targets_end` is where their targets end.
    fun<A> finish(Screen<A> screen, Int targets_end):
        if self.last <= self.first:
            return
        screen.text.drop_back(screen.text.size() - self.text_start)
        screen.label = "["s + to_string(self.first) + ".."s + to_string(self.last) + "]"s
        if targets_end > self.targets_start:
            screen.add_note("targets "s + to_string(self.targets_start) + ".."s + to_string(targets_end - 1) + " (not legal)"s)
        if self.rule.size() != 0:
            screen.add_note("("s + self.rule + ")"s)
        screen.line(self.content)
