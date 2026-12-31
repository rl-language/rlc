# Where everything on the screen goes. `ui.show` makes a `ScreenBox` for each widget, and the
# functions here give it a size and a place.
#
# It takes two walks. In the first, each widget opens a box, then those inside of it
# open theirs, and when they are done the outer one knows its size. The second is
# `place_all`: it goes from the outermost box to the innermost, and turns the places
# inside of each box into places in the window.
#
# All of this only needs numbers. It opens no window, so it runs also in the fuzzer.

import collections.vector
import math.numeric
import string

# The rectangle of a widget. Its position is counted from the box around it until
# `place_all`, and then from the top left of the window.
cls ScreenBox:
    Int x
    Int y
    Int width
    Int height
    # the position in the list after the last box inside of this one
    Int end
    # for an element of a list, its position there, otherwise -1
    Int number
    # whether those inside go in the middle, also when the box gets larger
    Bool centers
    # 0 when the boxes inside are side by side, 1 when one is under the other, and
    # otherwise -1
    Int axis
    # whether a `Wrap` around it can continue its boxes on the next line
    Bool flows
    # whether it only holds the box inside of it, as for a `Field`
    Bool is_field
    # how large the boxes inside are drawn, in percent. It is 0 when they are as large
    # as they say, and -1 in a `Viewport`, where the player chooses
    Int percent
    # the `Scaled` or the `Viewport` that it is in, by its position in the list, or
    # -1. Its place is counted in the pixels of that one
    Int frame
    # whether `lay_at_pixels` moved it already
    Bool placed
    # whether it is beside the mouse. It is not at its place, and cannot be clicked
    Bool beside

# The sizes that the widgets use, which `WithSizes` and `WithButtons` change.
cls WidgetSizes:
    # the side of a `Square`
    Int square
    Int font
    # the space between widgets
    Int gap
    # the space around the text of a button
    Int padding

    fun init():
        self.square = 64
        self.font = 28
        self.gap = 6
        self.padding = 8

# How wide and high a text is. Without a window there is no font to measure, so each
# character counts as much as one of usual size.
fun text_width(WidgetSizes look, Int characters) -> Int:
    return (characters * look.font * 2) / 5

fun text_height(WidgetSizes look) -> Int:
    return (look.font * 7) / 10

# Whether a byte starts a character. Those that take several bytes count once.
fun starts_character(Byte c) -> Bool:
    return (int(c) & 192) != 128

fun character_count(String text) -> Int:
    let count = 0
    let i = 0
    while i < text.size():
        if starts_character(text.get(i)):
            count = count + 1
        i = i + 1
    return count

fun character_count(StringLiteral text) -> Int:
    let count = 0
    let i = 0
    while text[i] != '\0':
        if starts_character(text[i]):
            count = count + 1
        i = i + 1
    return count

# The boxes of a screen, each before those inside of it.
cls ScreenLayout:
    Vector<ScreenBox> list
    WidgetSizes look
    # the box that is being made
    Int current
    # whether some box is beside the mouse
    Bool has_beside
    # the boxes with nothing behind them that can be clicked, as `InputBlocking`
    Vector<Int> blockers

    fun init():
        self.list.init()
        self.blockers.init()
        self.has_beside = false
        self.look.init()
        self.current = -1

    fun clear():
        self.list.clear()
        self.blockers.clear()
        self.has_beside = false
        self.look.init()
        self.current = -1

    # Opens a box in the current one, and returns its position.
    fun open() -> Int:
        let made : ScreenBox
        made.number = -1
        made.axis = -1
        made.frame = -1
        self.list.append(made)
        self.current = self.list.size() - 1
        self.list.back().end = self.current + 1
        return self.current

    # Says that the current box is beside the mouse.
    fun put_beside():
        self.now().beside = true
        self.has_beside = true

    # Finishes a box. The current one is then `around`.
    fun close(Int position, Int around):
        self.at(position).end = self.list.size()
        self.current = around

    # Forgets a box and those inside of it, since it shows nothing.
    fun forget(Int position, Int around):
        self.list.drop_back(self.list.size() - position)
        while self.blockers.size() != 0 and self.blockers.back() >= position:
            self.blockers.drop_back(1)
        self.current = around

    # The box at a position, which must be in the list. There is no check, since these
    # functions look at every box of the screen several times.
    fun at(Int position) -> ref ScreenBox:
        return self.list._data[position]

    # The current box. Do not keep it while others are opened.
    fun now() -> ref ScreenBox:
        return self.at(self.current)

    # Gives a size to the current box.
    fun size(Int width, Int height):
        ref box = self.now()
        box.width = width
        box.height = height

    # Gives the size of a text on one line to the current box. It takes the number of
    # characters, since most screens are made without anyone who reads the text.
    fun size_text(Int characters):
        self.size(text_width(self.look, characters), text_height(self.look))

    # Opens a box with a text, and closes it.
    fun add_text(String text):
        let around = self.current
        let position = self.open()
        self.size_text(character_count(text))
        self.close(position, around)

    # Returns a box that is directly inside of the current one, or the next one that takes
    # room if it is beside the mouse. It is the size of the list when there is none.
    fun next_inside(Int position) -> Int:
        if !self.has_beside:
            return position
        let i = position
        while i < self.list.size():
            if self.now().beside or !self.at(i).beside:
                return i
            i = self.at(i).end
        return i

    # Puts the boxes inside of the current one on top of each other, and makes it as
    # large as the largest of them.
    @never_inline
    fun lay_over():
        let width = 0
        let height = 0
        let i = self.next_inside(self.current + 1)
        while i < self.list.size():
            ref box = self.at(i)
            width = max(width, box.width)
            height = max(height, box.height)
            i = self.next_inside(box.end)
        self.size(width, height)

    # Puts them one after the other: side by side when `axis` is 0, and one under
    # the other when it is 1.
    @never_inline
    fun lay_in_line(Int axis):
        let along = 0
        let is_first = true
        let across = 0
        let i = self.next_inside(self.current + 1)
        while i < self.list.size():
            ref box = self.at(i)
            if !is_first:
                along = along + self.look.gap
            is_first = false
            if axis == 0:
                box.x = along
                along = along + box.width
                across = max(across, box.height)
            else:
                box.y = along
                along = along + box.height
                across = max(across, box.width)
            i = self.next_inside(box.end)
        self.now().axis = axis
        if axis == 0:
            self.size(along, across)
        else:
            self.size(across, along)

    # Moves the boxes of a line to the middle of its other side.
    fun center_line():
        let axis = self.now().axis
        let width = self.now().width
        let height = self.now().height
        let i = self.next_inside(self.current + 1)
        while i < self.list.size():
            ref box = self.at(i)
            if axis == 0:
                box.y = (height - box.height) / 2
            else if axis == 1:
                box.x = (width - box.width) / 2
            i = self.next_inside(box.end)

    # Puts them in rows of `columns`, by their numbers, where all of them are as large
    # as the largest. `count` is how many there would be if all of them showed.
    fun lay_in_grid(Int columns, Int count):
        let gap = self.look.gap
        let width = 0
        let height = 0
        let i = self.next_inside(self.current + 1)
        while i < self.list.size():
            ref box = self.at(i)
            width = max(width, box.width)
            height = max(height, box.height)
            i = self.next_inside(box.end)
        i = self.next_inside(self.current + 1)
        while i < self.list.size():
            ref box = self.at(i)
            box.x = (box.number % columns) * (width + gap)
            box.y = (box.number / columns) * (height + gap)
            box.width = width
            box.height = height
            i = self.next_inside(box.end)
        let rows = (count + columns - 1) / columns
        self.size(max(0, (columns * (width + gap)) - gap), max(0, (rows * (height + gap)) - gap))

    # Puts them side by side in lines that are at most `limit` pixels wide. What is in
    # a list, or in a row of buttons, continues on the next line too.
    fun lay_in_lines(Int limit):
        let line : LineOfBoxes
        line.gap = self.look.gap
        line.limit = limit
        let i = self.next_inside(self.current + 1)
        while i < self.list.size():
            let inside = self.inside_fields(i)
            if self.at(inside).flows:
                let j = inside + 1
                while j < self.at(inside).end:
                    line.add(self.at(j))
                    j = self.at(j).end
            else:
                line.add(self.at(i))
            i = self.next_inside(self.at(i).end)
        self.size(line.widest, line.y + line.height)
        i = self.next_inside(self.current + 1)
        while i < self.list.size():
            let end = self.at(i).end
            let inside = self.inside_fields(i)
            if self.at(inside).flows:
                while i <= inside:
                    self.at(i).width = line.widest
                    self.at(i).height = line.y + line.height
                    i = i + 1
            i = self.next_inside(end)

    # The box that a `Field` holds, or the one at `position` when that is not a `Field`.
    fun inside_fields(Int position) -> Int:
        let i = position
        while self.at(i).is_field and i + 1 < self.at(i).end:
            i = i + 1
        return i

    # Puts them on squares of a board: the x and y of each one are its column and its
    # row, and `pitch` is how far the squares are from each other.
    fun lay_on_squares(Int side, Int pitch):
        let i = self.next_inside(self.current + 1)
        while i < self.list.size():
            ref box = self.at(i)
            box.x = box.x * pitch
            box.y = box.y * pitch
            box.width = side
            box.height = side
            i = self.next_inside(box.end)

    # Puts them around pixels: the x and y of each one are where its middle goes. Those
    # at the same pixel go side by side, unless they are `stacked`.
    fun lay_at_pixels(Bool stacked):
        let i = self.next_inside(self.current + 1)
        while i < self.list.size():
            if stacked:
                ref box = self.at(i)
                box.x = box.x - (box.width / 2)
                box.y = box.y - (box.height / 2)
            else if !self.at(i).placed:
                self.lay_at_pixel(i, self.at(i).x, self.at(i).y)
            i = self.next_inside(self.at(i).end)

    # Puts a box and those after it that are at the same pixel side by side.
    fun lay_at_pixel(Int first, Int x, Int y):
        let width = 0 - self.look.gap
        let i = first
        while i < self.list.size():
            ref box = self.at(i)
            if !box.placed and box.x == x and box.y == y:
                width = width + self.look.gap + box.width
            i = self.next_inside(box.end)
        let left = x - (width / 2)
        i = first
        while i < self.list.size():
            ref box = self.at(i)
            if !box.placed and box.x == x and box.y == y:
                box.placed = true
                box.x = left
                box.y = y - (box.height / 2)
                left = left + box.width + self.look.gap
            i = self.next_inside(box.end)

    # Makes the current box larger than what is inside of it.
    fun pad(Int padding, Int least_width, Int least_height):
        ref around = self.now()
        around.width = max(least_width, around.width + (2 * padding))
        around.height = max(least_height, around.height + (2 * padding))
        let i = self.next_inside(self.current + 1)
        while i < self.list.size():
            ref box = self.at(i)
            box.x = box.x + padding
            box.y = box.y + padding
            i = self.next_inside(box.end)

    # Whether some box is directly inside of the current one.
    fun has_children() -> Bool:
        return self.next_inside(self.current + 1) < self.list.size()

    # The second walk: turns the places inside of the boxes into places in the window,
    # where the outermost box is `margin` pixels from the corner.
    fun place_all(Int margin):
        if self.list.size() == 0:
            return
        self.at(0).x = margin
        self.at(0).y = margin
        let i = 0
        while i < self.list.size():
            ref around = self.at(i)
            let x = around.x
            let y = around.y
            let frame = around.frame
            if around.percent != 0:
                # its own pixels start from its corner
                x = 0
                y = 0
                frame = i
            let end = around.end
            let j = i + 1
            while j < end:
                ref box = self.at(j)
                if around.centers:
                    box.x = (around.width - box.width) / 2
                    box.y = (around.height - box.height) / 2
                box.x = box.x + x
                box.y = box.y + y
                box.frame = frame
                j = box.end
            i = i + 1

    # Whether some of a box is in the window. What is in a `Viewport` or in a `Scaled`
    # counts as if it was, since the player can move there.
    fun is_in_window(Int position) -> Bool:
        ref box = self.at(position)
        if box.width <= 0 or box.height <= 0 or box.beside:
            return false
        if box.frame != -1:
            return true
        ref window = self.at(0)
        return box.x + box.width > 0 and box.y + box.height > 0 and box.x < window.width + (2 * window.x) and box.y < window.height + (2 * window.y)

    # Whether one box hides all of another.
    fun covers(Int above, Int below) -> Bool:
        ref over = self.at(above)
        ref under = self.at(below)
        if over.frame != under.frame or over.beside:
            return false
        if over.x > under.x or over.y > under.y:
            return false
        return over.x + over.width >= under.x + under.width and over.y + over.height >= under.y + under.height

# The lines of a `Wrap`, while boxes are added to them.
cls LineOfBoxes:
    Int gap
    Int limit
    Int x
    Int y
    Int height
    Int widest

    # Puts a box after the others, or in the next line if there is no room.
    fun add(ScreenBox box):
        if self.x != 0 and self.x + box.width > self.limit:
            self.x = 0
            self.y = self.y + self.height + self.gap
            self.height = 0
        box.x = self.x
        box.y = self.y
        self.widest = max(self.widest, self.x + box.width)
        self.height = max(self.height, box.height)
        self.x = self.x + box.width + self.gap
