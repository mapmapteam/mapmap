#!/usr/bin/env python3
"""Write the texts of the shaders shipped with MapMap where lupdate finds them.

Usage: python3 scripts/extract-shader-strings.py
Reads the ISF headers of resources/shaders/*.fs and writes src/core/ShaderStrings.cpp:
the name of each shader (from its file name), its description, and the labels, groups,
descriptions and option labels of its inputs, in the translation context "Shaders"
(see IsfShader::translated()). Run it after changing a shipped shader, then lupdate.
The test TestIsfShader::shippedTextsCanBeTranslated fails until it is run.
Requires only the Python 3 standard library.
"""

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CONTEXT = "Shaders"

# A copyright line of the header, as scripts/update-copyright.py writes it.
COPYRIGHT_LINE = re.compile(r"^ \* \(c\) .*$", re.MULTILINE)

HEADER = """\
/*
 * ShaderStrings.cpp
 *
 * Written by scripts/extract-shader-strings.py from resources/shaders: do not edit.
 *
{copyright} * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "ShaderLibrary.h"

#include <QCoreApplication>

namespace mmp {{

QStringList ShaderLibrary::shippedTexts()
{{
  // For lupdate: the texts of the shipped shaders, translated by IsfShader::translated().
  return {{
{entries}
  }};
}}

}} // namespace mmp
"""


# Words written in capitals in the name of a shader, as ACRONYMS in IsfShader.cpp.
ACRONYMS = {"cmyk", "hsl", "hsv", "rgb", "rgba", "yuv"}


def _word_of_name(word):
    """Return a word of a file name as it is written in the name of its shader."""
    if word in ACRONYMS:
        return word.upper()
    return word[0].upper() + word[1:] if word == word.lower() else word


def name_from_file_name(file_name):
    """Return the name of a generator from its file name, as IsfShader::nameFromFileName()."""
    words = [word for word in re.split(r"[-_ ]+", Path(file_name).stem) if word]
    return " ".join(_word_of_name(word) for word in words)


def header_of(path):
    """Return the JSON header of an ISF file."""
    text = path.read_text(encoding="utf-8")
    start = text.index("/*")
    end = text.index("*/", start + 2)
    return json.loads(text[start + 2:end])


def texts_of(path):
    """Return the texts of a shader that are shown to the user, in order."""
    header = header_of(path)
    texts = [name_from_file_name(path.name)]
    if header.get("DESCRIPTION"):
        texts.append(header["DESCRIPTION"])
    # The first category is the family of an effect in the menus.
    if any(shader_input.get("TYPE") == "image" for shader_input in header.get("INPUTS", [])):
        texts.extend(str(category).strip() for category in header.get("CATEGORIES", [])[:1])
    for shader_input in header.get("INPUTS", []):
        # The image of an effect is given by MapMap: it is not shown.
        if shader_input.get("TYPE") == "image":
            continue
        label = shader_input.get("LABEL") or shader_input.get("NAME", "")
        if "/" in label:
            group, label = label.rsplit("/", 1)
            texts.append(group.strip())
        texts.append(label.strip())
        if shader_input.get("DESCRIPTION"):
            texts.append(shader_input["DESCRIPTION"])
        texts.extend(str(option) for option in shader_input.get("LABELS", []))
    return texts


def copyright_of(path):
    """Return the copyright lines of the header of a file written before, each followed by a
    newline, then an empty comment line; nothing when it has none."""
    if not path.exists():
        return ""
    lines = COPYRIGHT_LINE.findall(path.read_text(encoding="utf-8"))
    return "".join(line + "\n" for line in lines) + " *\n" if lines else ""


def c_string(text):
    """Return a text as a C++ string literal."""
    return json.dumps(text, ensure_ascii=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0],
                                     formatter_class=argparse.ArgumentDefaultsHelpFormatter)
    parser.add_argument("--shaders", type=Path, default=ROOT / "resources" / "shaders",
                        help="folder of the shipped shaders")
    parser.add_argument("--output", type=Path, default=ROOT / "src" / "core" / "ShaderStrings.cpp",
                        help="file to write")
    args = parser.parse_args()

    texts = []
    for path in sorted(args.shaders.glob("*.fs")):
        for text in texts_of(path):
            if text not in texts:
                texts.append(text)
    entries = ",\n".join(f'    QT_TRANSLATE_NOOP("{CONTEXT}", {c_string(text)})' for text in texts)
    # The copyright lines belong to scripts/update-copyright.py: they are kept as they are.
    copyright_lines = copyright_of(args.output)
    args.output.write_text(HEADER.format(copyright=copyright_lines, entries=entries), encoding="utf-8")
    print(f"{len(texts)} texts written to {args.output}", file=sys.stderr)


if __name__ == "__main__":
    main()
