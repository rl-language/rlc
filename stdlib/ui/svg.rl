# SVG snapshots of interpreted scenes. Geometry uses the Canvas default theme
# and estimates text width without requiring a system font in the interpreter.
import ui.text

fun svg_escape(String value) -> String:
    let out : String
    let i = 0
    while i < value.size():
        let c = value.get(i)
        if c == '&':
            out.append("&amp;")
        else if c == '<':
            out.append("&lt;")
        else if c == '>':
            out.append("&gt;")
        else if c == '"':
            out.append("&quot;")
        else if c == '\n' or c == '\t' or c >= ' ' or int(c) < 0:
            out.append(c)
        i = i + 1
    return out

fun svg_attr(String out, StringLiteral key, Int n):
    out.append(" ")
    out.append(key)
    out.append("=\"")
    out.append(to_string(n))
    out.append("\"")

fun svg_node(String out, SvgNode node):
    out.append("<g data-role=\"")
    out.append(node.role)
    out.append("\" transform=\"translate(")
    out.append(to_string(node.x))
    out.append(" ")
    out.append(to_string(node.y))
    out.append(")\"")
    if node.click >= 0:
        svg_attr(out, "data-click", node.click)
    if node.secondary >= 0:
        svg_attr(out, "data-right-click", node.secondary)
    if node.click >= 0 or node.secondary >= 0:
        svg_attr(out, "data-width", node.w)
        svg_attr(out, "data-height", node.h)
    out.append(">\n")
    if node.click_label.size() != 0 or node.secondary_label.size() != 0:
        out.append("<title>")
        out.append(svg_escape(node.click_label))
        if node.secondary_label.size() != 0:
            out.append(" (right click: ")
            out.append(svg_escape(node.secondary_label))
            out.append(")")
        out.append("</title>\n")
    if node.fill.size() != 0 or node.stroke.size() != 0:
        out.append("<rect")
        svg_attr(out, "width", node.w)
        svg_attr(out, "height", node.h)
        if node.line_width > 0:
            svg_attr(out, "stroke-width", node.line_width)
        if node.radius > 0:
            svg_attr(out, "rx", node.radius)
        out.append(" fill=\"")
        if node.fill.size() == 0:
            out.append("none")
        else:
            out.append(node.fill)
        if node.stroke.size() != 0:
            out.append("\" stroke=\"")
            out.append(node.stroke)
        out.append("\"/>\n")
    if node.label.size() != 0:
        out.append("<text")
        if s(node.role) != "text":
            svg_attr(out, "x", node.w / 2)
            out.append(" text-anchor=\"middle\"")
        svg_attr(out, "y", node.h / 2 + node.font / 3)
        svg_attr(out, "font-size", node.font)
        out.append(" fill=\"")
        out.append(node.ink)
        out.append("\">")
        out.append(svg_escape(node.label))
        out.append("</text>\n")

fun svg_document(SvgLayout layout) -> String:
    ref root = layout.nodes.get(0)
    root.x = 8
    root.y = 8
    let out = "<svg xmlns=\"http://www.w3.org/2000/svg\" font-family=\"sans-serif\""s
    svg_attr(out, "width", root.w + 16)
    svg_attr(out, "height", root.h + 16)
    out.append(" viewBox=\"0 0 ")
    out.append(to_string(root.w + 16))
    out.append(" ")
    out.append(to_string(root.h + 16))
    out.append("\">\n<rect width=\"100%\" height=\"100%\" fill=\"#fafafa\"/>\n")
    let i = 0
    while i < layout.nodes.size():
        let j = i
        svg_node(out, layout.nodes.get(i))
        i = i + 1
        while j >= 0 and layout.nodes.get(j).end_index == i:
            ref node = layout.nodes.get(j)
            if node.selected:
                out.append("<rect fill=\"none\" stroke=\"#eb8c14\" stroke-width=\"3\"")
                svg_attr(out, "width", node.w)
                svg_attr(out, "height", node.h)
                out.append("/>\n")
            out.append("</g>\n")
            j = node.parent
    out.append("</svg>\n")
    return out

# Capture one frame. Keep the view to dispatch its data-click IDs with click_ui.
fun<G> render_svg(G game, TextView view) -> String:
    view.layout.start()
    walk_ui(game, view, -1)
    view.layout.finish()
    view.layout.active = false
    let result = svg_document(view.layout)
    view.layout.nodes.clear()
    return result

fun<G> render_svg(G game) -> String:
    let view : TextView
    return render_svg(game, view)
