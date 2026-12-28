"""Show one SVG frame at a time from an interpreted RLC game."""
import argparse
import io
import queue
import subprocess
import sys
import threading
import xml.etree.ElementTree as ET


def frames(stream):
    """The interpreter may put its prompt on the opening SVG line."""
    parts = []
    for line in stream:
        if not parts:
            _, start, rest = line.partition("<svg ")
            if not start:
                continue
            line = start + rest
        parts.append(line)
        if "</svg>" in line:
            yield "".join(parts)
            parts.clear()


def targets(node, x=0, y=0):
    """Flatten the backend's nested translations in paint order."""
    if "transform" in node.attrib:
        dx, dy = map(int, node.get("transform")[10:-1].split())
        x += dx
        y += dy
    for button, key in [(1, "data-click"), (3, "data-right-click")]:
        if key in node.attrib:
            yield (button, node.get(key), x, y,
                   int(node.get("data-width")), int(node.get("data-height")))
    for child in node:
        yield from targets(child, x, y)


def hit(regions, button, px, py):
    for key, action, x, y, w, h in reversed(regions):
        if button == key and x <= px < x + w and y <= py < y + h:
            return action


def show(process, pygame, resvg_py):
    inbox = queue.Queue()

    def read():
        try:
            for frame in frames(process.stdout):
                inbox.put(frame)
        finally:
            inbox.put(None)

    reader = threading.Thread(target=read)
    reader.start()
    try:
        display(process, pygame, resvg_py, inbox)
    finally:
        if process.poll() is None:
            process.terminate()
        reader.join()


def display(process, pygame, resvg_py, inbox):
    screen = pygame.display.set_mode((800, 600), pygame.RESIZABLE)
    clock = pygame.time.Clock()
    picture = None
    waiting = True
    dirty = True
    pygame.display.set_caption("rlc-svg — loading")
    while True:
        if not inbox.empty():
            frame = inbox.get()
            if frame is None:
                if process.wait() or picture is None:
                    raise SystemExit("rlc stopped without producing the next SVG")
                waiting = True
                pygame.display.set_caption("rlc-svg — finished")
            else:
                regions = list(targets(ET.fromstring(frame)))
                png = resvg_py.svg_to_bytes(
                    svg_string=frame, sans_serif_family={"win32": "Arial", "darwin": "Helvetica"}.get(sys.platform, "DejaVu Sans"),
                )
                picture = pygame.image.load(io.BytesIO(png), "frame.png")
                waiting = False
                dirty = True
                pygame.display.set_caption("rlc-svg")
        if dirty:
            screen.fill("#343434")
            if picture is not None:
                bounds = picture.get_rect().fit(screen.get_rect())
                screen.blit(pygame.transform.smoothscale(picture, bounds.size), bounds)
            pygame.display.flip()
            dirty = False
        for event in pygame.event.get():
            if event.type == pygame.QUIT:
                return
            if event.type == pygame.VIDEORESIZE:
                dirty = True
            if event.type != pygame.MOUSEBUTTONDOWN or waiting or dirty:
                continue
            x, y = event.pos
            action = hit(regions, event.button,
                         (x - bounds.x) * picture.get_width() / bounds.w,
                         (y - bounds.y) * picture.get_height() / bounds.h)
            if action is not None and process.poll() is None:
                process.stdin.write(f"click {action}\n")
                process.stdin.flush()
                waiting = True
                pygame.display.set_caption("rlc-svg — waiting")
        clock.tick(30)


def main():
    from rlc import stdlib_file

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sources", nargs="+")
    parser.add_argument("-i", "--include", action="append", default=[])
    parser.add_argument("--rlc", default="rlc")
    parser.add_argument("--stdlib")
    parser.add_argument("-o", "--output", help="save the initial SVG and exit")
    args = parser.parse_args()
    entry = stdlib_file("ui/svg_entry.rl", args.rlc, args.stdlib)
    cmd = [args.rlc, *args.sources, entry, "-i", entry.parent.parent, "--safe"]
    for path in args.include:
        cmd.extend(["-i", path])
    if args.output:
        raise SystemExit(subprocess.call(cmd + ["--interpret=preview_svg", "-o", args.output]))
    try:
        import pygame
        import resvg_py
    except ImportError:
        parser.error("install pygame and resvg-py to open the viewer")
    pygame.init()
    try:
        with subprocess.Popen(cmd + ["--interact=interact_svg"], stdin=subprocess.PIPE,
                              stdout=subprocess.PIPE, encoding="utf-8") as process:
            show(process, pygame, resvg_py)
    finally:
        pygame.quit()


if __name__ == "__main__":
    main()
