# Pixel layout recorded during the typed scene traversal. Nodes are in paint
# order. Children keep local coordinates until serialization.
import ui.scene
import math.numeric

cls SvgStyle:
    Int square
    Int font
    Int gap
    String ink

cls SvgNode:
    StringLiteral role
    Int parent
    Int end_index
    Int x
    Int y
    Int w
    Int h
    Int columns
    Int cell_w
    Int cell_h
    Int line_width
    Int radius
    String fill
    String stroke
    String label
    Int font
    String ink
    String click_label
    String secondary_label
    Int click
    Int secondary
    Bool selected

fun svg_color(Color color, String fallback) -> String:
    if color is Rgb:
        return "rgb("s + to_string(color.r) + ","s + to_string(color.g) + ","s + to_string(color.b) + ")"s
    if color is Palette:
        if as_int(color) != 0:
            return s(color.as_string_literal())
    return fallback

fun svg_size(Size value, Int inherited) -> Int:
    if value is Int:
        return value
    return inherited

cls SvgLayout:
    Bool active
    SvgStyle style
    Vector<SvgNode> nodes
    Int current
    Int last

    fun init():
        self.nodes.init()
        self.active = false
        self.style.ink.init()
        self.style.square = 64
        self.style.font = 20
        self.style.gap = 6
        self.current = -1
        self.last = -1

    fun start():
        self.nodes.clear()
        self.current = -1
        self.last = -1
        self.style.square = 64
        self.style.font = 20
        self.style.gap = 6
        self.style.ink = "#141414"s
        self.active = true
        self.begin("scene")

    fun begin(StringLiteral role):
        if !self.active:
            return
        let node : SvgNode
        node.parent = self.current
        node.role = role
        node.click = -1
        node.secondary = -1
        node.font = self.style.font
        node.ink = self.style.ink
        self.current = self.nodes.size()
        self.nodes.append(node)

    fun finish():
        if !self.active:
            return
        self.last = self.current
        ref node = self.nodes.get(self.current)
        node.end_index = self.nodes.size()
        self.current = node.parent
        let gap = self.style.gap
        if node.columns > 0:
            let i = self.last + 1
            let k = 0
            while i < node.end_index:
                ref child = self.nodes.get(i)
                child.x = k % node.columns * (node.cell_w + gap)
                child.y = k / node.columns * (node.cell_h + gap)
                node.w = max(node.w, child.x + node.cell_w)
                node.h = max(node.h, child.y + node.cell_h)
                k = k + 1
                i = child.end_index
        if self.current < 0 or (node.w == 0 and node.h == 0):
            return
        ref parent = self.nodes.get(self.current)
        if parent.columns > 0:
            parent.cell_w = max(parent.cell_w, node.w)
            parent.cell_h = max(parent.cell_h, node.h)
            return
        if s(parent.role) == "row":
            if parent.w != 0:
                node.x = parent.w + gap
        else if s(parent.role) != "layers":
            if parent.h != 0:
                node.y = parent.h + gap
        parent.w = max(parent.w, node.x + node.w)
        parent.h = max(parent.h, node.y + node.h)

    fun text(String label, Bool button):
        if !self.active:
            return
        if button:
            self.begin("button")
        else:
            self.begin("text")
        ref node = self.nodes.back()
        node.label = label
        node.w = (label.size() * node.font * 56 + 99) / 100
        node.h = node.font
        if button:
            node.w = node.w + 16
            node.h = node.h + 16
            node.fill = "#dcdcdc"s
            node.radius = 4
        self.finish()
