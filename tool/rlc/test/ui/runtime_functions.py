# Checks that export_runtime_functions of ui/interface.rl names every function
# of a game that ui/canvas/base.mjs calls: runtime_functions.py UI_FOLDER
import os
import re
import sys

folder = sys.argv[1]
with open(os.path.join(folder, "canvas", "base.mjs"), encoding="utf-8") as file:
    runtime = re.sub(r"//[^\n]*", "", file.read())
with open(os.path.join(folder, "interface.rl"), encoding="utf-8") as file:
    body = file.read().split("fun export_runtime_functions():")[1].split("\n\n")[0]
exported = set(re.findall(r"export_always\(\"(\w+)\"\)", body))

called = set(re.findall(r"\brl\.([a-z]\w*)", runtime))
called |= set(re.findall(r"\bgame\.([a-z]\w*)\(", runtime))
for names in re.findall(r"\{([^{}]*)\} = state\.rl\b", runtime):
    called |= {name.strip() for name in names.split(",") if name.strip()[:1].islower()}
# preconditions come with their functions, and these are functions of every
# value in the wrapper
called = {name.removeprefix("can_") for name in called} - {"clone", "dispose"}

assert "is_done" in called and "enumerate" in called and "resumption_group" in called, called
missing = called - exported
if missing:
    sys.exit("add to export_runtime_functions: " + ", ".join(sorted(missing)))
