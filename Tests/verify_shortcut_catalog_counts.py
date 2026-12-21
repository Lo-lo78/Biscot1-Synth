"""Fail before the Windows build if catalog changes leave stale row-count tests."""
from collections import Counter
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
source = (root / "Source/ShortcutPreferences.h").read_text(encoding="utf-8")
tests = (root / "Tests/ShortcutSettingsTests.cpp").read_text(encoding="utf-8")
catalog = source.split("inline const std::array definitions {", 1)[1].split("\n};", 1)[0]
retired = source.split("inline bool retiredSeekCommand", 1)[1].split("}", 1)[0]
retired_ids = set(re.findall(r'id=="([^"]+)"', retired))

def active_catalog(macros):
    active = [True]
    ids = []
    for line in catalog.splitlines():
        line = line.strip()
        if line.startswith("#if "):
            # The catalogue uses only these nested target checks. Fail loudly
            # on future preprocessor constructs rather than miscount them.
            m = re.fullmatch(r"#if defined\((\w+)\)", line)
            assert m, line
            active.append(active[-1] and m[1] in macros)
        elif line == "#endif":
            active.pop()
        elif line.startswith("#"):
            raise AssertionError(f"Unknown catalogue directive: {line}")
        elif active[-1]:
            m = re.search(r'Definition\s*\{"([^"]+)"', line)
            if m:
                ids.append(m[1])
    assert len(active) == 1
    assert len(ids) == len(set(ids)), "Duplicate command IDs"
    return ids

# The implementation classifies IDs by these scope prefixes and removes
# retired commands from the editor; verify those rules have not changed.
assert 'id.startsWith("sidCtl")' in source and 'id.startsWith("trackerPage")' in source
assert 'id.startsWith("pat")' in source and 'id.startsWith("song")' in source
assert 'if(retiredSeekCommand(row))return -1;' in source
def counts(ids):
    c = Counter()
    for id in ids:
        if id in retired_ids:
            continue
        if id.startswith("sidCtl"):
            c[2] += 1
        elif id.startswith(("trackerPage", "pat", "song")):
            c[1] += 1
        else:
            c[0] += 1
    return tuple(c[i] for i in range(3))

# The three assertions in the real JUCE runtime test remain strict and
# independently verified by the Windows executable.
expected = [tuple(map(int, x)) for x in re.findall(
    r"check\(counts\[0\]==(\d+)&&counts\[1\]==(\d+)&&counts\[2\]==(\d+)\);", tests)]
assert len(expected) == 3, expected
for (name, macros), expected_count in zip([
    ("Portable", {"BISCOT_NATIVE_SID_PLAYER", "BISCOT_PORTABLE_PLAYER"}),
    ("VST3", {"BISCOT_NATIVE_SID_PLAYER"}),
    ("Synth only", set()),
], expected):
    ids = active_catalog(macros)
    actual = counts(ids)
    assert actual == expected_count, f"{name}: actual {actual}, test expects {expected_count}"
    print(f"{name}: {len(ids)} total, visible groups {actual}")
