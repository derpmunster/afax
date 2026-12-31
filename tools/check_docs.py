#!/usr/bin/env python3
"""Checks the documentation against the repository. Standard library only, no build, about a second.

    python3 tools/check_docs.py          exit code 0 and "docs are as they should be", or 1 and a list of what is wrong

It finds: links to files or headings that do not exist; paths and file names in `code` or in shell blocks that are not in the
repository; symbols given as `path:Symbol` that the file does not contain; files over their word limit; decisions that miss
in the index, or whose mark and index disagree; OPEN (Qn) without a question n in the status file; tests named by a tag
or title that no test has; counts that disagree. It reminds of texts that have to follow a release.
It cannot tell whether a sentence is true. Settings first, the rest is the same in every repository."""
import re, subprocess, sys
from pathlib import Path

# ---- Settings of this repository ------------------------------------------------------------------------------------------
LIMITS = {                                   # current documents: every path is checked, and the words are counted (None: no limit)
    "CLAUDE.md": 1300, "AGENTS.md": 40, "README.md": None, "KNOWN_ISSUES.md": None, "docs/STATUS.md": 600, "docs/architecture.md": 2100,
    "docs/EFFECT_DSP.md": 1300, "docs/BINDING_DECISIONS.md": 800, "docs/TRAPS.md": 1200, "docs/HISTORY.md": 400, "docs/RELEASING.md": None,
    "docs/themes.md": None, "docs/manual/README.md": None, "docs/playbooks/*.md": 1000,
}
HISTORY = ["DECISIONS.md", "PLAN.md", "PROGRESS.md", "docs/BUILD_PROMPT.md", "docs/ROADMAP.md", "docs/prompts/*.md"]       # old notes: only links and `path:Symbol` are checked
DECISIONS = "DECISIONS.md"
STATUS = "docs/STATUS.md"                    # has the table of open questions: a row begins with | Qn |
NOT_HERE = {                                 # named on purpose, and not in the repository: files users have, other products' files, build output
    "Favourites.txt", "AfAX.settings", "SHA256SUMS.txt", "vocal.wav", "drums_mine.wav", "out.wav", "in.wav", "timings.json", "manual-data.json", "inventory.md", "stack_5.png",
    "Documents/AfAX/Stacks", "Documents/AfAX", "poljin/", "poljin/docs/STATUS.md", "niilbongo/engine", "niilbongo/engine/Tracks.h",
}
AFTER_RELEASE = []                           # texts that follow only when a release is out: (file, pattern with one group)
TESTS = None                                 # tests are named here by their titles and tags, which are checked below
TITLES = "tests/*.cpp"                       # where a test's title or [tag] in the documents has to be found
SAME = {}                                    # the version is written in CMakeLists.txt only
COUNTS = {                                   # what is counted: (file, pattern), and where the number is written: (file, pattern with one group)
    "stacks": [("src/StackPresets.cpp", r'\n        \{ "[A-Z]'), ("README.md", r"one of (\d+) ready-made stacks"), ("tests/StackTests.cpp", r"names\.size\(\) >= (\d+)")],
    "effects": [("src/effects/EffectRegistry.cpp", r"\n    \{ EffectId::"), ("README.md", r"All (\d+) effects"), ("docs/architecture.md", r"effects\[(\d+)\]"), ("CLAUDE.md", r"with (\d+) effects")],
}
BUILT = ("build", "/", "~", "loops", "wide", "shots", "origin/", "claude/", "refs/", "installer/art/out")        # what begins like this is made while building, or is no path
# ---------------------------------------------------------------------------------------------------------------------------

ROOT = Path(__file__).resolve()
while not (ROOT / ".git").exists():
    if ROOT == ROOT.parent: sys.exit("not in a git repository")
    ROOT = ROOT.parent
FILES = subprocess.run(["git", "ls-files", "-co", "--exclude-standard", "-z"], cwd=ROOT, capture_output=True, text=True, check=True).stdout.split("\0")[:-1]
FILES = [f for f in FILES if (ROOT / f).exists()]
FOLDERS = {str(p) for f in FILES for p in Path(f).parents} - {"."}
TOPS = {f.split("/")[0] for f in FILES if "/" in f}
NAMES = {}
for f in FILES: NAMES.setdefault(f.split("/")[-1], []).append(f)
ENDINGS = {Path(f).suffix for f in FILES if Path(f).suffix} - {".0"}
wrong, looked = [], 0

def text_of(path): return (ROOT / path).read_text(encoding="utf-8", errors="replace")
def matching(pattern): return sorted(f for f in FILES if Path(f).match(pattern) and f.count("/") == pattern.count("/"))
def heading_ids(text):
    """The anchors GitHub gives to headings."""
    ids, seen = set(), {}
    for h in re.findall(r"^#{1,6} +(.+?) *$", re.sub(r"^```.*?^```", "", text, flags=re.M | re.S), re.M):
        h = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", h).replace("`", "")
        a = re.sub(r"[^\w\- ]", "", h.lower()).replace(" ", "-")
        n = seen.get(a, 0); seen[a] = n + 1; ids.add(a if n == 0 else f"{a}-{n}")
    return ids

def find(name, beside):
    """The files a name in the text can mean: from the root, beside the document, or by its bare name."""
    name = name.rstrip("/")
    for base in (name, str(Path(beside).parent / name)):
        if base in FILES: return [base]
        if base in FOLDERS: return [base]
    if any(c in name for c in "*?"): return [f for f in FILES if Path(f).match(name)]
    return NAMES.get(name, []) if "/" not in name else [f for f in FILES if f.endswith("/" + name)]

def is_path(token):
    if token in NOT_HERE or token.startswith(BUILT) or "<" in token or "..." in token or "://" in token: return False
    if not re.fullmatch(r"[\w.\-*/ ]+", token): return False
    if "/" in token: return token.split("/")[0] in TOPS or Path(token).suffix in ENDINGS
    return " " not in token and Path(token).suffix in ENDINGS and bool(Path(token).stem.strip("*."))

def check(doc, old):
    global looked
    text = text_of(doc); say = lambda what: wrong.append(f"{doc}: {what}")
    prose = re.sub(r"^```.*?^```", "", text, flags=re.M | re.S); fences = re.findall(r"^```.*?\n(.*?)^```", text, re.M | re.S)
    for target in re.findall(r"\]\(<?([^)>\s]+)>?\)", re.sub(r"`[^`\n]*`", "", prose)):
        if re.match(r"[a-z]+:", target): continue
        looked += 1
        path, _, anchor = target.replace("%20", " ").partition("#")
        there = doc if not path else str((ROOT / doc).parent.joinpath(path).resolve().relative_to(ROOT))
        if there not in FILES and there not in FOLDERS: say(f"dead link {target}")
        elif anchor and there.endswith(".md") and anchor not in heading_ids(text_of(there)): say(f"no heading for {target}")
    for token in re.findall(r"`([^`\n]+)`", prose):
        symbol = re.fullmatch(r"([\w.\-/]+\.\w+):([A-Za-z_][\w:]*)", token)
        if symbol:
            looked += 1; hits = find(symbol[1], doc); last = symbol[2].split("::")[-1]
            if not hits: say(f"no file {symbol[1]} (for {token})")
            elif not any(re.search(rf"\b{re.escape(last)}\b", text_of(h)) for h in hits): say(f"{symbol[1]} has no {last}")
        elif not old:
            whole = " " not in token or find(token, doc)                    # a name with spaces in it, or a command: then its words
            for word in [token] if whole else token.split():
                if (whole or "/" in word) and is_path(word):
                    looked += 1
                    if not find(word, doc): say(f"no file {word}")
    if old: return
    for line in "\n".join(fences).splitlines():
        for token in re.findall(r"[\w.\-/]+", line.split("  #")[0]):
            if token.split("/")[0] in TOPS and "/" in token:
                looked += 1
                if not find(token, doc): say(f"no file {token} (in a shell block)")
    for q in set(re.findall(r"OPEN \(Q(\d+)\)", text)):
        if not re.search(rf"^\| *Q{q} *\|", text_of(STATUS), re.M): say(f"OPEN (Q{q}), but {STATUS} has no Q{q}")

def check_decisions():
    """Here an entry that holds has no mark. One that something has overtaken begins with a line **Changed by Dn: ...** or **Changed since: ...**"""
    text = text_of(DECISIONS); say = lambda what: wrong.append(f"{DECISIONS}: {what}")
    rows = re.findall(r"^\| *(D\d+) *\|.*\|([^|]*)\| *$", text, re.M); index = dict(rows)
    parts = re.split(r"^## (D\d+):", text, flags=re.M); entries = dict(zip(parts[1::2], parts[2::2]))
    for d in sorted({d for d, _ in rows if [r[0] for r in rows].count(d) > 1}): say(f"{d} is in the index twice")
    if len(parts[1::2]) != len(entries): say("a number is used twice")
    for d in sorted(set(index) ^ set(entries), key=lambda d: int(d[1:])): say(f"{d} is {'not in the index' if d in entries else 'in the index only'}")
    for d, body in entries.items():
        mark = re.search(r"^\*\*Changed (by|since)\b([^:]*):", body, re.M)
        if bool(mark) != ("Changed" in index.get(d, "")): say(f"the index and the entry of {d} disagree on whether it holds")
        for by in re.findall(r"D\d+", mark[2] if mark else ""):
            if by not in entries: say(f"{d} is changed by {by}, which is not there")
    for f in current:
        for d in set(re.findall(r"\bD\d+\b", text_of(f))) - set(entries): wrong.append(f"{f}: there is no decision {d}")

def check_titles():
    """Tags such as `[silence]` and titles in "quotes" that the documents name as tests."""
    tests = "\n".join(text_of(f) for f in matching(TITLES)); titles = re.findall(r'TEST_CASE \("([^"]*)"', tests); tags = set(re.findall(r"\[\w+\]", " ".join(re.findall(r'TEST_CASE \("[^"]*", "([^"]*)"', tests))))
    for f in current:
        text = text_of(f)
        for quoted in re.findall(r"`((?:\[\w+\],?)+)`", text) + re.findall(r'afax_tests "((?:\[\w+\],?)+)"', text):
            for tag in re.findall(r"\[\w+\]", quoted):
                if tag not in tags: wrong.append(f"{f}: no test has the tag {tag}")
        for title in re.findall(r"(?:Guards?: |tests? (?:is )?|in )\"([A-Z][^\"\n]{25,})\"", text):
            if not any(t.startswith(title.rstrip(".")) for t in titles): wrong.append(f"{f}: no test is called {title}")

def check_numbers():
    def first(path, pattern):
        found = re.search(pattern, text_of(path), re.M) if (ROOT / path).exists() else None
        if not found: wrong.append(f"{path}: nothing there looks like {pattern}")
        return found[1] if found else None
    for what, places in SAME.items():
        says = {path: first(path, pattern) for path, pattern in places}
        if len(set(says.values()) - {None}) > 1: wrong.append(f"{what}: " + ", ".join(f"{v} in {p}" for p, v in says.items()))
    for what, ((path, pattern), *places) in COUNTS.items():
        n = len(re.findall(pattern, text_of(path)))
        for p, q in places:
            if (v := first(p, q)) and int(v.replace(",", "")) != n: wrong.append(f"{p}: says {v} {what}, {path} has {n}")
    now = first(*SAME["version"][0]) if "version" in SAME else None
    for path, pattern in AFTER_RELEASE:
        if (v := first(path, pattern)) and now and v != now: print(f"reminder: {path} is at {v}, the code at {now}. It follows when {now} is released")
    if TESTS:
        there = set(re.findall(TESTS[1], text_of(TESTS[0])))
        for f in [*current, *old]:
            for n in re.findall(TESTS[2], text_of(f)):
                if n not in there: wrong.append(f"{f}: there is no render test {n}")

current = {f: n for pattern, n in LIMITS.items() for f in matching(pattern)}
for pattern in LIMITS:
    if not matching(pattern): wrong.append(f"{pattern}: missing")
for f, most in current.items():
    check(f, old=False); words = len(text_of(f).split())
    if most and words > most: wrong.append(f"{f}: {words} words, the limit is {most}")
old = [f for pattern in HISTORY for f in matching(pattern) if f not in current]
for f in old: check(f, old=True)
if DECISIONS: check_decisions()
if TITLES: check_titles()
check_numbers()
print("\n".join(wrong) if wrong else f"docs are as they should be ({len(current) + len(old)} files, {looked} links, paths and symbols)")
sys.exit(1 if wrong else 0)
