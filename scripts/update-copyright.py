#!/usr/bin/env python3
"""Write the authors of each source file of MapMap in its header, from the history of git.

Usage: python3 scripts/update-copyright.py [--check] [file ...]

Each person who changed a file gets one line, with the years of their commits on it,
in the order of their first contribution:

     * (c) 2013-2026 Sofian Audry
     * (c) 2014-2018 Dame Diongue

What is not a contribution: a commit that only changes spaces or blank lines, only the
lines of the authors, only renames the file, or that .git-blame-ignore-revs lists (the
mass edits: moves, namespaces, renamings across the code). The names of people come
from .mailmap, which gives each person one name. An author of the header that the
history does not know, such as the authors of code older than MapMap, is kept, with its
notes; the line of "MapMap contributors" is dropped. A file without the licence header
is left as it is. Requires git and the Python 3 standard library.
"""

import argparse
from pathlib import Path
import re
import subprocess
import sys

# The source files whose headers the script writes, and those it leaves alone.
SOURCE_PATTERNS = ("src/*.h", "src/*.cpp", "src/*.mm", "tests/*.h", "tests/*.cpp")
THIRD_PARTY_PREFIXES = ("src/control/qosc/",)
GENERATED_PREFIX = "moc_"

# The list of the mass edits, which is also the list that git blame and GitHub ignore.
IGNORED_REVISIONS_FILE = ".git-blame-ignore-revs"

# A line of an author: " * (c) 2013 Name", " * (c) 2013-2026 Name", " * Copyright (c) 2013 Name".
AUTHOR_LINE = re.compile(r"^ \* (?:Copyright )?\([cC]\) (\d{4})(?:-(\d{4}))? (.+?)\s*$")
# A note under the line of an author, indented: "          Based on code from Drone".
NOTE_LINE = re.compile(r"^ \*\s{2,}\S")
# A blank line of a comment.
BLANK_LINE = re.compile(r"^ \*?\s*$")
# What follows a name: " -- info(@)example(.)org" or " <info@example.org>".
CONTACT = re.compile(r"\s+(?:--\s.*|<[^>]*>)$")
# The first line of the licence, which says that a header is there.
LICENCE_START = " * This program is free software"
# The name that says nothing of who wrote the file.
VAGUE_NAME = "MapMap contributors"

# What git log writes before each commit (%x00 in its format).
COMMIT_MARK = "\x00"


def author_name(text):
    """Return the name of an author line, without the address that may follow it."""
    return CONTACT.sub("", text).strip()


def author_line(first, last, name):
    """Return the line of an author for the given years."""
    years = str(first) if first == last else "{}-{}".format(first, last)
    return " * (c) {} {}".format(years, name)


def read_header_authors(lines):
    """Return where the lines of the authors are, and the authors with their years and notes.

    The result is (start, end, entries): lines[start:end] hold the authors; each entry is
    [first, last, name, notes]. With no author, start and end are where to insert them, or
    None when the file has no licence header.
    """
    if not lines or not lines[0].startswith("/*"):
        return None, None, []
    closing = next((i for i, line in enumerate(lines) if "*/" in line), None)
    licence = next((i for i, line in enumerate(lines[:closing]) if line.startswith(LICENCE_START)), None)
    if closing is None or licence is None:
        return None, None, []

    start = next((i for i in range(licence) if AUTHOR_LINE.match(lines[i])), None)
    if start is None:
        return licence, licence, []
    entries = []
    end = start
    while end < licence and (AUTHOR_LINE.match(lines[end]) or (entries and NOTE_LINE.match(lines[end]))):
        match = AUTHOR_LINE.match(lines[end])
        if match:
            first = int(match.group(1))
            entries.append([first, int(match.group(2) or first), author_name(match.group(3)), []])
        else:
            entries[-1][3].append(lines[end])
        end += 1
    return start, end, entries


def rewrite(text, history):
    """Return the text of a file with the authors of its header and of its history.

    history maps the name of each person who contributed to the file to the first and the
    last years of their commits. Returns None for a file without the licence header.
    """
    lines = text.split("\n")
    start, end, entries = read_header_authors(lines)
    if start is None:
        return None

    # The authors of the header first, in their order, each once, then the others, by name.
    authors = []
    known = {}
    for first, last, name, notes in entries:
        if name == VAGUE_NAME:
            continue
        if name in known:
            known[name][0] = min(known[name][0], first)
            known[name][1] = max(known[name][1], last)
            known[name][3].extend(notes)
        else:
            known[name] = [first, last, name, list(notes)]
            authors.append(known[name])
    for name in sorted(history):
        first, last = history[name]
        if name in known:
            known[name][0] = min(known[name][0], first)
            known[name][1] = max(known[name][1], last)
        else:
            entry = [first, last, name, []]
            authors.append(entry)
            known[name] = entry
    if not authors:
        return text
    order = sorted(range(len(authors)), key=lambda index: (authors[index][0], index))

    block = []
    for index in order:
        first, last, name, notes = authors[index]
        block.append(author_line(first, last, name))
        block.extend(notes)
    if start == end:
        # A header without authors: they go before the licence, after a blank line.
        if start > 0 and not BLANK_LINE.match(lines[start - 1]):
            block.insert(0, " *")
        block.append(" *")
    return "\n".join(lines[:start] + block + lines[end:])


def is_contribution(changed_lines):
    """Return true when the lines a commit changed in a file are more than its authors.

    A note line counts as a line of the authors only next to them, so that a commit that
    changes an indented list of a comment elsewhere in the file still counts.
    """
    touches_authors = any(AUTHOR_LINE.match(line) for line in changed_lines)
    for line in changed_lines:
        if AUTHOR_LINE.match(line) or BLANK_LINE.match(line):
            continue
        if touches_authors and NOTE_LINE.match(line):
            continue
        return True
    return False


def ignored_revisions(path):
    """Return the commits that the list of mass edits names."""
    if not path.exists():
        return set()
    revisions = set()
    for line in path.read_text().splitlines():
        line = line.split("#", 1)[0].strip()
        if line:
            revisions.add(line)
    return revisions


def file_history(path, ignored):
    """Return the people who contributed to a file, with the first and last years of their commits."""
    output = subprocess.run(
        ["git", "log", "--follow", "-w", "--ignore-blank-lines", "--no-color", "-p",
         "--format=%x00%H%x09%aN%x09%ad", "--date=format:%Y", "--", str(path)],
        check=True, capture_output=True, text=True, encoding="utf-8", errors="replace").stdout
    history = {}
    for chunk in output.split(COMMIT_MARK)[1:]:
        heading, _, diff = chunk.partition("\n")
        revision, name, year = heading.split("\t")
        if revision in ignored:
            continue
        changed = [line[1:] for line in diff.split("\n")
                   if line[:1] in "+-" and line and not line.startswith(("+++", "---"))]
        if not is_contribution(changed):
            continue
        first, last = history.get(name, (int(year), int(year)))
        history[name] = (min(first, int(year)), max(last, int(year)))
    return history


def source_files():
    """Return the source files of MapMap that git knows, third-party and generated code left out."""
    output = subprocess.run(["git", "ls-files", "--", *SOURCE_PATTERNS],
                            check=True, capture_output=True, text=True).stdout
    return [Path(name) for name in output.splitlines()
            if not name.startswith(THIRD_PARTY_PREFIXES) and not Path(name).name.startswith(GENERATED_PREFIX)]


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0],
                                     formatter_class=argparse.ArgumentDefaultsHelpFormatter)
    parser.add_argument("files", nargs="*", type=Path,
                        help="files to update; every source file when none is given")
    parser.add_argument("--check", action="store_true",
                        help="change nothing; list the files whose authors are not up to date, and fail if there are any")
    parser.add_argument("--ignore-revs-file", type=Path, default=Path(IGNORED_REVISIONS_FILE),
                        help="list of the mass edits, which are not contributions")
    args = parser.parse_args()

    ignored = ignored_revisions(args.ignore_revs_file)
    outdated = []
    skipped = []
    for path in args.files or source_files():
        text = path.read_text(encoding="utf-8")
        updated = rewrite(text, file_history(path, ignored))
        if updated is None:
            skipped.append(path)
        elif updated != text:
            outdated.append(path)
            if not args.check:
                path.write_text(updated, encoding="utf-8")

    for path in skipped:
        print("No licence header, left as it is: {}".format(path), file=sys.stderr)
    for path in outdated:
        print(("Authors not up to date: {}" if args.check else "Updated: {}").format(path))
    return 1 if args.check and outdated else 0


if __name__ == "__main__":
    sys.exit(main())
