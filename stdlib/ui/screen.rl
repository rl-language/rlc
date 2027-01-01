# What one player sees of a game, and what they can click.
#
# `ui.show` fills a `Screen` from the rules of `to_scene`, without a window. `rlc
# --interpret=show` prints the first screen of a game, and `--interpret=play_ui` plays
# it from the keyboard. The fuzz mode `ui` clicks on it.

import string
import serialization.print
import collections.vector
import ui.screen_layout
import ui.values

# One thing on the screen that can be clicked. A widget that takes both buttons
# of the mouse has two. `A` is a type that holds any action of the game, as
# `AnyGameAction`.
#
# In tic-tac-toe, the second square of the board has the `action` `GameMark {x: 1, y:
# 0}`. When it has a mark already, `legal` is false.
cls<A> ClickTarget:
    # the widget, by its position in the `boxes` of the screen
    Int box
    # 1 for the left button, 3 for the right one, and 0 for the mouse over it
    Int button
    Bool legal
    # the name of the type of the action, or `Select<"unit">`
    StringLiteral makes
    A action
    # Whether it is a `Select`, with its name and the value that it selects. Such a
    # click has no action.
    Bool is_select
    StringLiteral selects
    Int value

    # Whether a click plays an action, and does not only select.
    fun plays() -> Bool:
        return self.legal and !self.is_select

# What is selected under a name, with a `Select`.
cls Selection:
    String name
    Int value

# A field of an element of a list, for `Get`. `depth` says which of the lists around
# the widget has the element, from the outermost.
cls ElementNumber:
    Int depth
    StringLiteral field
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

const MAX_NUMBERS = 16

# The numbers in an action, or those given to a function. They are at most
# `MAX_NUMBERS`.
cls ActionNumbers:
    Int[MAX_NUMBERS] values
    Int count

    fun append(Int number):
        assert(self.count < MAX_NUMBERS, "an action of an interface has too many numbers")
        self.values[self.count] = number
        self.count = self.count + 1

    fun size() -> Int:
        return self.count

    fun get(Int position) -> Int:
        return self.values[position]

# A click that plays an action with what is selected. With a unit selected it plays one
# action, and with another unit another. It is kept so that nothing has to be selected
# to know them.
cls ClickAfterSelecting:
    # the widget, or -1 for those that are there only when it is legal
    Int box
    Int button
    StringLiteral makes
    ActionNumbers numbers
    # the numbers that are what is selected under `selection`, and those that can be any
    Bool[MAX_NUMBERS] are_selected
    Bool[MAX_NUMBERS] can_be_any
    StringLiteral selection

# Where the lists of a `Screen` ended, to forget what comes after.
cls ScreenMark:
    Int targets
    Int after_selecting

# A line of the text of the screen, which belongs to the box at the same position.
cls BoxText:
    # the widget, or nothing for one that has no line of its own
    String title
    # the part of the game that it shows, after the one around it
    String label
    # the file, line and column of the rule that says how, if this is its first box
    String rule
    # whether those inside have lines of their own, even when there is only one
    Bool lists

# A text that takes long to write, kept by the name that it was written from.
cls ShortName:
    String full
    String short

# How many types a value can hold, as `A | B` holds two.
fun<A> count_types(A any) -> Int:
    let count = 0
    for field of any:
        count = count + 1
    return count

# The position of the type of `action` among those that `any` can hold, or -1.
fun<A, M> position_in(A any, M action) -> Int:
    let found = -1
    let position = 0
    for field of any:
        if field is M:
            found = position
        position = position + 1
    return found

# The position of the type that a value holds now.
fun<A> held_position(A any) -> Int:
    let position = 0
    for field of any:
        using Type = type(field)
        if any is Type:
            return position
        position = position + 1
    return -1

# The interface as the player `viewer` sees it. -1 is somebody who only sees what
# everyone knows, and -2 sees everything.
cls<A> Screen:
    Int viewer
    Vector<Selection> selections
    # the widgets, and what can be clicked
    ScreenLayout boxes
    Vector<ClickTarget<A>> targets

    # What to find. Whoever only plays the game needs neither the texts nor what is
    # not legal, and it is much faster without them.
    Bool described
    Bool only_legal
    # Which types of action the game waits for, by their positions in `A`, or nothing when
    # that is not known. With `only_legal`, the clicks for the others are not looked at.
    Vector<Bool> waited
    # whether to keep what could be played after selecting something else
    Bool finds_after_selecting
    Vector<ClickAfterSelecting> after_selecting
    # Whether something else changes with the selection, so that only showing the game
    # again tells what.
    Bool depends_on_selection
    # whether a value asked what is selected
    Bool reads_selection

    # the texts, when `described`
    Vector<BoxText> words
    Vector<String> effects
    Vector<String> target_rules

    Vector<ShortName> names

    # The rest is where `show` is now: the elements around the widget, with
    # their positions and their fields, the outermost first.
    Vector<Int> indices
    Vector<ElementNumber> elements
    # what the next box starts with
    BoxText next
    # the rule for the part of the game that is being shown
    String rule
    # the rules of simulation_events that wait for a widget
    Vector<String> event_rules
    # whether it is beside the mouse, where nothing can be clicked
    Bool beside
    # what an `EveryIndex` and a `Stacked` tell to the widget inside
    Bool every_index
    Bool stacked
    Bool is_over

    fun init():
        self.viewer = -1
        self.selections.init()
        self.boxes.init()
        self.targets.init()
        self.described = false
        self.only_legal = false
        self.waited.init()
        self.finds_after_selecting = false
        self.after_selecting.init()
        self.depends_on_selection = false
        self.reads_selection = false
        self.words.init()
        self.effects.init()
        self.target_rules.init()
        self.names.init()
        self.indices.init()
        self.elements.init()
        __builtin_construct_do_not_use(self.next)
        self.rule.init()
        self.event_rules.init()
        self.beside = false
        self.every_index = false
        self.stacked = false
        self.is_over = false

    # Says that the game waits for the types of some actions, and for no other.
    fun wait_for(Vector<A> moves):
        self.waited.clear()
        let any : A
        self.waited.resize(count_types(any))
        let i = 0
        while i < moves.size():
            self.waited.get(held_position(moves.get(i))) = true
            i = i + 1

    # Whether a click that plays an action can be skipped, since the game waits for others.
    fun<M> can_skip(M action) -> Bool:
        if !self.only_legal or self.waited.size() == 0:
            return false
        let any : A
        let position = position_in(any, action)
        if position == -1:
            return false
        return !self.waited.get(position)

    # Forgets what is shown, and keeps the viewer and what is selected.
    fun clear():
        self.boxes.clear()
        self.targets.clear()
        self.after_selecting.clear()
        self.depends_on_selection = false
        self.words.clear()
        self.effects.clear()
        self.target_rules.clear()
        self.indices.clear()
        self.elements.clear()
        self.event_rules.clear()
        self.beside = false
        self.every_index = false
        self.stacked = false
        if self.described:
            self.start_words()

    fun start_words():
        let nothing : BoxText
        self.next = nothing

    # Opens the box of a widget, and returns its position. `next` says which part of the
    # game it is about.
    fun open_box() -> Int:
        if self.described:
            self.words.append(self.next)
            self.start_words()
        return self.boxes.open()

    # Closes a box, or forgets it with all that is inside of it when it is not shown.
    fun close_box(Int position, Int around, Bool shown, ScreenMark before):
        if shown:
            self.boxes.close(position, around)
            return
        self.boxes.forget(position, around)
        if self.after_selecting.size() != before.after_selecting:
            # it may show with something else selected
            self.depends_on_selection = true
        self.after_selecting.drop_back(self.after_selecting.size() - before.after_selecting)
        self.forget_targets(before.targets)
        if self.described:
            self.words.drop_back(self.words.size() - position)

    # Keeps only the first targets.
    fun forget_targets(Int count):
        self.targets.drop_back(self.targets.size() - count)
        if self.described:
            self.effects.drop_back(self.effects.size() - count)
            self.target_rules.drop_back(self.target_rules.size() - count)

    fun mark() -> ScreenMark:
        let made : ScreenMark
        made.targets = self.targets.size()
        made.after_selecting = self.after_selecting.size()
        return made

    # Says what the current widget is, in the text of the screen.
    fun describe(String title):
        if self.described:
            self.words.get(self.boxes.current).title = title

    # Gives the current widget lines below it, one for each of those inside of it.
    fun list_children():
        if self.described:
            self.words.get(self.boxes.current).lists = true

    # Gives a size to the current widget, in pixels.
    fun size(Int width, Int height):
        self.boxes.size(width, height)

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
    fun find_selection(StringLiteral name) -> Int:
        let i = 0
        while i < self.selections.size():
            if self.selections.get(i).name == name:
                return i
            i = i + 1
        return -1

    # What is selected under a name. It is not known when nothing is.
    fun selected(StringLiteral name) -> GivenNumber:
        self.reads_selection = true
        let i = self.find_selection(name)
        if i != -1:
            return known_number(self.selections.get(i).value)
        let nothing : GivenNumber
        return nothing

    # Selects a value.
    fun select(StringLiteral name, Int value):
        let i = self.find_selection(name)
        if i != -1:
            self.selections.get(i).value = value
            return
        let made : Selection
        made.name = s(name)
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

    # Whether a player can click a target: it is legal, some of it is in the window, and
    # nothing takes its clicks. The topmost legal target under the mouse takes the
    # click, so that a unit does not hide its square.
    fun can_be_clicked(Int position) -> Bool:
        ref target = self.targets.get(position)
        if !target.legal:
            return false
        return self.is_reachable(target.box, target.button, position + 1)

    # As above, for a click with a button on some box. `next` is the first target that
    # is over it.
    fun is_reachable(Int box, Int button, Int next) -> Bool:
        if !self.boxes.is_in_window(box):
            return false
        let i = next
        while i < self.targets.size():
            ref other = self.targets.get(i)
            if other.legal and other.button == button and other.box != box:
                if self.boxes.covers(other.box, box):
                    return false
            i = i + 1
        let inside = self.boxes.list.get(box).end
        for blocker in self.boxes.blockers:
            if blocker >= inside and self.boxes.covers(blocker, box):
                return false
        return true

    # The whole screen as text. It is empty unless the screen is `described`.
    fun text() -> String:
        let writer : ScreenWriter
        if self.words.size() != 0:
            self.write_boxes(writer, 0, 0)
        return writer.text

    # Writes a box, and those inside of it below. A box with a single one inside has it
    # on the same line.
    fun write_boxes(ScreenWriter writer, Int position, Int depth):
        let line : ScreenLine
        let last = self.fill_line(writer, line, position)
        writer.write(line, depth)
        self.write_inside(writer, last, depth + 1)

    fun write_inside(ScreenWriter writer, Int position, Int depth):
        let i = position + 1
        let group : EqualLines
        while i < self.boxes.list.get(position).end:
            if !self.is_silent(i):
                let line : ScreenLine
                let last = self.fill_line(writer, line, i)
                let is_plain = self.boxes.list.get(i).number != -1 and !line.has_legal and !self.has_lines(last)
                if !is_plain or !group.can_add(line):
                    group.write(writer, depth)
                if is_plain:
                    group.add(line)
                else:
                    writer.write(line, depth)
                    self.write_inside(writer, last, depth + 1)
            i = self.boxes.list.get(i).end
        group.write(writer, depth)

    # Whether a box has nothing to say, as the text before a `Titled`.
    fun is_silent(Int position) -> Bool:
        if self.words.get(position).title.size() != 0:
            return false
        return self.boxes.list.get(position).end == position + 1

    fun has_lines(Int position) -> Bool:
        let i = position + 1
        while i < self.boxes.list.get(position).end:
            if !self.is_silent(i):
                return true
            i = self.boxes.list.get(i).end
        return false

    # Returns the only box inside of one, or -1 when they are more or have their own lines.
    fun only_child(Int position) -> Int:
        if self.words.get(position).lists:
            return -1
        let found = -1
        let i = position + 1
        while i < self.boxes.list.get(position).end:
            if !self.is_silent(i):
                if found != -1 or self.boxes.list.get(i).number != -1:
                    return -1
                found = i
            i = self.boxes.list.get(i).end
        return found

    # The position of the first target of a box, or of those after it. The targets are
    # in the order of their boxes.
    fun first_target_of(Int box) -> Int:
        let low = 0
        let high = self.targets.size()
        while low < high:
            let middle = (low + high) / 2
            if self.targets.get(middle).box < box:
                low = middle + 1
            else:
                high = middle
        return low

    # Fills the line that starts with a box, and returns the last box in it.
    fun fill_line(ScreenWriter writer, ScreenLine line, Int position) -> Int:
        let i = position
        line.start(self.boxes.list.get(i))
        while true:
            line.add(self.words.get(i), self.boxes.list.get(i))
            let j = self.first_target_of(i)
            while j < self.targets.size() and self.targets.get(j).box == i:
                line.add_target(j, self.targets.get(j).button, self.targets.get(j).legal, self.effects.get(j), writer.new_rule(self.target_rules.get(j)))
                j = j + 1
            let next = self.only_child(i)
            if next == -1:
                return i
            i = next
        return i

# A line of the text of a screen, which can be about several boxes.
cls ScreenLine:
    String label
    # the widgets, also with where their boxes are
    String widgets
    String content
    String targets
    String rule
    # the first and the last target
    Int first_target
    Int last_target
    Bool has_legal
    Int number
    # the box that is not written yet
    Int x
    Int y
    Int width
    Int height
    # where the box of the whole line is
    ScreenBox box

    fun start(ScreenBox box):
        self.box = box
        self.number = box.number
        self.first_target = -1
        self.last_target = -1

    fun add(BoxText words, ScreenBox box):
        if words.label.size() != 0:
            if self.label.size() != 0 and words.label.get(0) != '[':
                self.label.append(".")
            self.label.append(words.label)
        if self.rule.size() == 0:
            self.rule = words.rule
        if words.title.size() == 0:
            return
        if self.content.size() != 0:
            if box.x != self.x or box.y != self.y or box.width != self.width or box.height != self.height:
                self.content.append(" "s + self.place() + " "s + self.box_size())
            self.content.append(" > ")
            self.widgets.append(" > ")
        self.content.append(words.title)
        self.widgets.append(words.title)
        self.x = box.x
        self.y = box.y
        self.width = box.width
        self.height = box.height

    # 8,40
    fun place() -> String:
        return to_string(self.x) + ","s + to_string(self.y)

    # 64x64
    fun box_size() -> String:
        return to_string(self.width) + "x"s + to_string(self.height)

    fun add_target(Int number, Int button, Bool legal, String effect, String rule):
        if self.first_target == -1:
            self.first_target = number
        self.last_target = number
        self.has_legal = self.has_legal or legal
        self.targets.append("  target "s + to_string(number))
        if button == 3:
            self.targets.append(", right click")
        if button == 0:
            self.targets.append(", mouse over")
        self.targets.append(": "s + effect)
        if !legal:
            self.targets.append(" (not legal)")
        if rule.size() != 0:
            self.targets.append(" ("s + rule + ")"s)

# Writes the lines of a screen. A rule is not written again when it is that of the line
# before.
cls ScreenWriter:
    String text
    String last_rule
    String last_target_rule

    # Returns the rule of a click, or nothing when it is that of the click before.
    fun new_rule(String rule) -> String:
        if rule == self.last_target_rule:
            return ""s
        if rule.size() != 0:
            self.last_target_rule = rule
        return rule

    fun write(ScreenLine line, Int depth):
        self.write_line(depth, line.label, line.content, line.place() + " "s + line.box_size(), line.targets, line.rule)

    fun write_line(Int depth, String label, String content, String place, String targets, String rule):
        let i = 0
        while i < depth:
            self.text.append("  ")
            i = i + 1
        if label.size() != 0:
            self.text.append(label + ": "s)
        self.text.append(content + "  "s + place)
        self.text.append(targets)
        if rule.size() != 0 and !(rule == self.last_rule):
            self.text.append("    ("s + rule + ")"s)
        if rule.size() != 0:
            self.last_rule = rule
        self.text.append("\n")

# Elements of a list that are one after the other and look the same, where nothing
# is legal. They take a single line:
#
#     [0..12]: Switch > Square gray  8,8 to 844,8, each 64x64    targets 0..12 (not legal)
#
# A mark breaks a run of identical cells in the screen description.
#
# | Before | After |
# | --- | --- |
# | ![EqualLines before](../../imgs/ui/reference/EqualLines_before.png) | ![EqualLines after](../../imgs/ui/reference/EqualLines_after.png) |
cls EqualLines:
    ScreenLine first
    ScreenLine last
    Int count

    # Whether a line comes after the others and says the same.
    fun can_add(ScreenLine line) -> Bool:
        if self.count == 0:
            return true
        return line.number == self.last.number + 1 and line.widgets == self.first.widgets and line.width == self.first.width and line.height == self.first.height

    fun add(ScreenLine line):
        if self.count == 0:
            self.first = line
        self.last = line
        self.count = self.count + 1

    fun write(ScreenWriter writer, Int depth):
        if self.count == 1:
            writer.write(self.first, depth)
        if self.count > 1:
            let label = "["s + to_string(self.first.number) + ".."s + to_string(self.last.number) + "]"s
            let place = self.first.place() + " to "s + self.last.place() + ", each "s + self.first.box_size()
            let targets : String
            if self.first.first_target != -1:
                targets = "  targets "s + to_string(self.first.first_target) + ".."s + to_string(self.last.last_target) + " (not legal)"s
            writer.write_line(depth, label, self.first.content, place, targets, self.first.rule)
        self.count = 0
