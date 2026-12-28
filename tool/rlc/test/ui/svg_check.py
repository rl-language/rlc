"""Check the viewer protocol against real interpreted games."""
import io
import sys
import xml.etree.ElementTree as ET

sys.path.insert(0, sys.argv[1])
from play_svg import frames, targets, hit

case = sys.argv[2]
with open(sys.argv[3], encoding="utf-8") as stream:
    output = stream.read()
docs = list(frames(io.StringIO(output)))
trees = [ET.fromstring(doc) for doc in docs]
regions = [list(targets(tree)) for tree in trees]
for tree, areas in zip(trees, regions):
    assert tree.tag == "{http://www.w3.org/2000/svg}svg"
    assert sorted(int(area[1]) for area in areas) == list(range(len(areas)))
    for _, _, x, y, w, h in areas:
        assert 0 <= x < x + w <= int(tree.get("width"))
        assert 0 <= y < y + h <= int(tree.get("height"))

if case == "marks":
    assert "Invalid or unavailable action" in output
    assert list(map(len, regions)) == [9, 8, 7]
    assert "<title>GameMark {x: 1, y: 0}</title>" in docs[0]
    assert hit(regions[0], 1, 180, 60) == "1"
    assert hit(regions[1], 1, 180, 60) is None
    assert ">player 2<" in docs[1] and ">X<" in docs[1]
    assert ">player 1<" in docs[2] and ">O<" in docs[2]
elif case == "take":
    assert list(map(len, regions)) == [1, 1, 0]
    assert [t.find(".//{*}text").text for t in trees] == ["2", "1", "0"]
elif case == "cards":
    assert len(docs) == 3
    for doc in docs:
        assert doc.count("Face down") == 2 and "Your card" not in doc
    assert "GamePassTurn" in docs[0] and not regions[-1]
elif case == "orders":
    assert len(docs) == 5
    assert len(trees[0].find(".//*[@data-role='grid']")) == 29 * 28
    assert regions[0][0][2:4] == (8 + 27 * 23, 8 + 8 * 23)
    assert docs[2].count('data-role="piece"') == 7
    assert "GameBeginMove" not in docs[2]
    assert "#eb8c14" in docs[3] and "GameBeginMove" in docs[3]
    assert "GameBeginMove" not in docs[4] and "GameEndMove" in docs[4]
elif case == "dual":
    assert len(docs) == 2 and not regions[1]
    assert trees[0].find(".//{*}text").text == "A & <B>"
    assert hit(regions[0], 1, 10, 10) == "0"
    assert hit(regions[0], 3, 10, 10) == "1"
    assert ">2</text>" in docs[1]
