"""Test the script that writes the authors of each file from its history, with Python's standard library."""

import os
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile
import textwrap
import unittest

TESTS = Path(__file__).resolve().parent
SCRIPT = TESTS.parent / "scripts" / "update-copyright.py"
MODULE = runpy.run_path(str(SCRIPT))
REWRITE = MODULE["rewrite"]

LICENCE = """\
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
"""


def header(*lines):
    """Return a file whose header has the given lines between its name and its licence."""
    middle = "".join(" *{}\n".format(" " + line if line else "") for line in lines)
    return "/*\n * Thing.cpp\n *\n" + middle + LICENCE + "\nint x;\n"


class RewriteTest(unittest.TestCase):
    def test_writes_one_line_per_author_by_first_contribution_without_emails(self):
        text = header("(c) 2014 Sofian Audry -- info(@)example(.)org",
                      "(c) 2013 Alexandre Quessy -- alexandre(@)example(.)org", "")
        history = {"Sofian Audry": (2013, 2026), "Alexandre Quessy": (2013, 2020), "Dame Diongue": (2016, 2017)}
        self.assertEqual(REWRITE(text, history), header("(c) 2013-2026 Sofian Audry",
                                                        "(c) 2013-2020 Alexandre Quessy",
                                                        "(c) 2016-2017 Dame Diongue", ""))

    def test_drops_the_line_of_the_contributors(self):
        text = header("(c) 2026 MapMap contributors", "")
        self.assertEqual(REWRITE(text, {"Sofian Audry": (2026, 2026)}), header("(c) 2026 Sofian Audry", ""))

    def test_keeps_authors_older_than_the_history_with_their_notes(self):
        text = header("(c) 2013 Sofian Audry -- info(@)example(.)org",
                      "(c) 2012 Jean-Sebastien Senecal",
                      "(c) 2004 Mathieu Guindon, Julien Keable",
                      "          Based on code from Drone http://github.com/sofian/drone", "")
        history = {"Sofian Audry": (2013, 2016)}
        self.assertEqual(REWRITE(text, history), header(
            "(c) 2004 Mathieu Guindon, Julien Keable",
            "          Based on code from Drone http://github.com/sofian/drone",
            "(c) 2012 Jean-Sebastien Senecal",
            "(c) 2013-2016 Sofian Audry", ""))

    def test_keeps_the_years_of_the_header_before_the_history(self):
        text = header("Copyright (c) 2010 Alexandre Quessy <alexandre@example.org>", "")
        self.assertEqual(REWRITE(text, {"Alexandre Quessy": (2013, 2014)}),
                         header("(c) 2010-2014 Alexandre Quessy", ""))

    def test_keeps_an_author_of_the_header_absent_from_the_history(self):
        text = header("(c) 2014 Dame Diongue -- dame(@)example(.)org", "")
        self.assertEqual(REWRITE(text, {"Sofian Audry": (2015, 2015)}),
                         header("(c) 2014 Dame Diongue", "(c) 2015 Sofian Audry", ""))

    def test_joins_the_lines_of_one_author(self):
        text = header("Copyright (c) 2010 Alexandre Quessy <alexandre@example.org>",
                      "Copyright (c) 2010 Tristan Matthews <tristan@example.org>",
                      "(c) 2013 Sofian Audry -- info(@)example(.)org",
                      "(c) 2013 Alexandre Quessy -- alexandre(@)example(.)org",
                      "(c) 2020 Alexandre Quessy -- alexandre(@)example(.)org", "")
        history = {"Alexandre Quessy": (2013, 2026), "Sofian Audry": (2013, 2026)}
        self.assertEqual(REWRITE(text, history), header("(c) 2010-2026 Alexandre Quessy",
                                                        "(c) 2010 Tristan Matthews",
                                                        "(c) 2013-2026 Sofian Audry", ""))

    def test_adds_the_authors_to_a_header_without_them(self):
        text = header("Unit tests for the things.", "")
        self.assertEqual(REWRITE(text, {"Sofian Audry": (2026, 2026)}),
                         header("Unit tests for the things.", "", "(c) 2026 Sofian Audry", ""))

    def test_leaves_a_file_without_licence_header(self):
        self.assertIsNone(REWRITE("// NOTE: a note.\n\nint main() {}\n", {"Sofian Audry": (2013, 2026)}))

    def test_rewriting_twice_changes_nothing(self):
        history = {"Sofian Audry": (2013, 2026), "Dame Diongue": (2016, 2017)}
        once = REWRITE(header("(c) 2013 Sofian Audry -- info(@)example(.)org", ""), history)
        self.assertEqual(REWRITE(once, history), once)


class HistoryTest(unittest.TestCase):
    """Runs the script on a small repository made for the test."""

    def git(self, *args, author=("Tats", "info@example.org"), date="2014-05-01T12:00:00"):
        environment = dict(os.environ, GIT_AUTHOR_NAME=author[0], GIT_AUTHOR_EMAIL=author[1],
                           GIT_COMMITTER_NAME=author[0], GIT_COMMITTER_EMAIL=author[1],
                           GIT_AUTHOR_DATE=date, GIT_COMMITTER_DATE=date)
        return subprocess.run(["git", *args], cwd=self.repository, env=environment, check=True,
                              capture_output=True, text=True).stdout

    def commit(self, text, message, **identity):
        (self.repository / "src" / "Thing.cpp").write_text(text)
        self.git("add", "-A")
        self.git("commit", "-q", "-m", message, **identity)
        return self.git("rev-parse", "HEAD").strip()

    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.repository = Path(self.directory.name)
        self.git("init", "-q")
        (self.repository / "src").mkdir()
        (self.repository / ".mailmap").write_text("Sofian Audry <info@example.org> Tats <info@example.org>\n")
        start = header("(c) 2014 Sofian Audry -- info(@)example(.)org", "")
        self.commit(start, "Add the thing")
        self.commit(start.replace("int x;", "int x;\nint y;"), "Add y",
                    author=("baydam", "dame@example.org"), date="2016-03-01T12:00:00")
        # Neither spaces alone, nor the authors alone, nor a mass edit are a contribution.
        self.commit(start.replace("int x;", "int  x;\nint y;"), "Align",
                    author=("Someone", "someone@example.org"), date="2018-01-01T12:00:00")
        self.commit(header("(c) 2014 Someone Else", "").replace("int x;", "int  x;\nint y;"), "Credit",
                    author=("Other", "other@example.org"), date="2019-01-01T12:00:00")
        mass = self.commit(header("(c) 2014 Someone Else", "").replace("int x;", "namespace a { int  x;\nint y; }"),
                           "Put everything in a namespace", author=("Third", "third@example.org"),
                           date="2020-01-01T12:00:00")
        (self.repository / ".git-blame-ignore-revs").write_text("# Namespace\n{}\n".format(mass))
        (self.repository / ".mailmap").write_text("Sofian Audry <info@example.org> Tats <info@example.org>\n"
                                                  "Dame Diongue <dame@example.org> baydam <dame@example.org>\n")

    def tearDown(self):
        self.directory.cleanup()

    def run_script(self, *args):
        return subprocess.run([sys.executable, str(SCRIPT), *args], cwd=self.repository,
                              capture_output=True, text=True)

    def test_writes_the_authors_found_in_the_history(self):
        self.assertEqual(self.run_script("--check").returncode, 1)
        self.assertEqual(self.run_script().returncode, 0)
        text = (self.repository / "src" / "Thing.cpp").read_text()
        self.assertIn(" * (c) 2014 Someone Else\n * (c) 2014 Sofian Audry\n * (c) 2016 Dame Diongue\n *\n", text)
        self.assertNotIn("Third", text)
        self.assertNotIn("Other", text)
        self.assertEqual(self.run_script("--check").returncode, 0)

    def test_an_update_of_the_authors_is_not_a_contribution(self):
        self.run_script()
        self.git("commit", "-q", "-a", "-m", "Update the authors", author=("Fourth", "fourth@example.org"),
                 date="2021-01-01T12:00:00")
        self.assertEqual(self.run_script("--check").returncode, 0)


if __name__ == "__main__":
    unittest.main()
