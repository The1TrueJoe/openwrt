#!/usr/bin/env python3
# add-maintainers.py MAINTAINERS PATCH: place a patch's MAINTAINERS additions
# when its hunk context no longer matches (other series landed next to it).
# A new entry goes next to the entry sharing the longest title prefix, in
# title order; field lines added to an existing entry go into that entry
# (found by its title or by the context line above them) in field order.
import os, re, sys

ORDER = "MRLSWQBCPTFXNK"
path, patch = sys.argv[1], sys.argv[2]
text = open(patch).read()
m = re.search(r"^diff --git a/MAINTAINERS b/MAINTAINERS\n(.*?)(?=^diff --git |^-- \n|\Z)", text, re.S | re.M)
if not m:
    sys.exit(0)
title_re = re.compile(r"^[A-Z0-9][^\t:]*$")
field_re = re.compile(r"^([A-Z]):\t")
new_entries, field_adds = [], []  # field_adds: (title or None, context line, [lines])
for hunk in re.split(r"^@@[^\n]*\n", m.group(1), flags=re.M)[1:]:
    title, ctx, block = None, None, []
    def flush():
        global block
        if block:
            if title_re.match(block[0]):
                new_entries.append(block)
            else:
                field_adds.append((title, ctx, block))
            block = []
    for line in hunk.split("\n"):
        if line.startswith("+"):
            if line[1:] == "":
                flush()
            else:
                block.append(line[1:])
        else:
            flush()
            if line[:1] in (" ", "-"):
                body = line[1:]
                if body == "":
                    title = None
                elif title_re.match(body):
                    title = body
                ctx = body or ctx
    flush()

lines = open(path).read().split("\n")
def starts():
    return [i for i in range(1, len(lines) - 1)
            if lines[i - 1] == "" and title_re.match(lines[i]) and field_re.match(lines[i + 1])]
def entry_of(i):
    s = [j for j in starts() if j <= i]
    return s[-1] if s else None

for title, ctx, add in field_adds:
    st = starts()
    if title is not None:
        idx = next((i for i in st if lines[i] == title), None)
    else:
        hit = next((i for i in range(len(lines)) if lines[i] == ctx and field_re.match(ctx)), None)
        idx = entry_of(hit) if hit is not None else None
    if idx is None:
        sys.exit(f"{os.path.basename(patch)}: no entry for {add} (title {title!r}, context {ctx!r})")
    end = idx + 1
    while end < len(lines) and lines[end] != "":
        end += 1
    for a in add:
        if a in lines[idx:end]:
            continue
        k = ORDER.index(a[0])
        pos = end
        for j in range(idx + 1, end):
            fm = field_re.match(lines[j])
            if fm and (ORDER.index(fm.group(1)) > k or (fm.group(1) == a[0] and lines[j] > a)):
                pos = j
                break
        lines.insert(pos, a)
        end += 1

def prefix(a, b):
    n = 0
    while n < min(len(a), len(b)) and a[n].lower() == b[n].lower():
        n += 1
    return n
for e in new_entries:
    st = [i for i in starts() if lines[i] != "THE REST"]
    t = e[0]
    if t in (lines[i] for i in st):
        continue
    k = max(range(len(st)), key=lambda j: (prefix(lines[st[j]], t), -j))
    if lines[st[k]].lower() > t.lower():
        while k > 0 and lines[st[k - 1]].lower() > t.lower() and prefix(lines[st[k - 1]], t) >= prefix(lines[st[k]], t):
            k -= 1
        pos = st[k]
    else:
        while k + 1 < len(st) and lines[st[k + 1]].lower() < t.lower() and prefix(lines[st[k + 1]], t) >= prefix(lines[st[k]], t):
            k += 1
        pos = st[k + 1] if k + 1 < len(st) else next(i for i in starts() if lines[i] == "THE REST")
    lines[pos:pos] = e + [""]
open(path, "w").write("\n".join(lines))
