"""The Markdown behind the Player's user guide, read once for the PDF and for the site.

make_user_guide_pdf.py and make_user_guide_site.py turn what `parse` gives into pages.
"""

import os
from pathlib import Path
import re
import struct
from urllib.parse import unquote

from markdown_it import MarkdownIt
from markdown_it.token import Token


ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / "docs"
README = ROOT / "README.md"
INSTALLATION = DOCS / "installation.md"
GUIDE = DOCS / "user-guide.md"
DETECTION = DOCS / "detection.md"
READING = DOCS / "psg-visualization.md"
CHAPTERS = (INSTALLATION, GUIDE, DETECTION, READING)
REPOSITORY = os.environ.get("GITHUB_REPOSITORY") or "Pixel-Matter/uZX"  # GitHub Actions sets it, a fork's to the fork
GITHUB = f"https://github.com/{REPOSITORY}"

MARKDOWN = MarkdownIt("commonmark").enable("table")


def player_version():
    return re.search(r'UZX_PLAYER_VERSION "([^"]+)"', (ROOT / "versions.cmake").read_text())[1]


def parse(path):
    """The file's markdown-it tokens. A heading's meta has its `anchor`, as GitHub makes it; comments are gone, and
    an <img> on a line of its own, which sets a width for GitHub, is a picture like any other."""
    tokens, seen = [], {}
    source = MARKDOWN.parse(path.read_text(encoding="utf-8"))
    for i, token in enumerate(source):
        if token.type == "heading_open":
            anchor = re.sub(r"[^\w\- ]", "", plain(source[i + 1]).lower()).replace(" ", "-")
            repeat = seen.get(anchor, 0)
            seen[anchor] = repeat + 1
            token.meta["anchor"] = f"{anchor}-{repeat}" if repeat else anchor
        if token.type != "html_block":
            tokens.append(token)
        elif match := re.fullmatch(r'<img src="([^"]+)" width="\d+" alt="([^"]*)">', token.content.strip()):
            image = Token("image", "img", 0, attrs={"src": match[1], "alt": ""}, content=match[2],
                          children=[Token("text", "", 0, content=match[2])])
            tokens += [Token("paragraph_open", "p", 1, block=True),
                       Token("inline", "", 0, level=1, block=True, children=[image], content=token.content),
                       Token("paragraph_close", "p", -1, block=True)]
        elif not token.content.startswith("<!--"):
            raise ValueError(f"{path.name}: HTML in the text: {token.content}")
    return tokens


def plain(inline):
    return "".join(child.content for child in inline.children if child.type in ("text", "code_inline"))


def sections(tokens):
    """Splits a file at its ## headings: what comes before the first, then a list for each."""
    starts = [i for i, token in enumerate(tokens) if token.type == "heading_open" and token.tag == "h2"]
    return [tokens[a:b] for a, b in zip([0, *starts], [*starts, len(tokens)])]


def local(source, href):
    """The file and the anchor that a link in `source` leads to; no file for a link out of the repository."""
    if re.match(r"[a-z]+:", href):
        return None, ""
    name, _, anchor = href.partition("#")
    return (source.parent / unquote(name)).resolve() if name else source, unquote(anchor)


def online(path, anchor):
    """A file of the repository on GitHub."""
    address = path.relative_to(ROOT).as_posix().replace(" ", "%20")
    return f"{GITHUB}/blob/develop/{address}" + (f"#{anchor}" if anchor else "")


def pixels(path):
    data = path.read_bytes()
    if path.suffix == ".png":
        return struct.unpack(">II", data[16:24])
    if path.suffix == ".gif":
        return struct.unpack("<HH", data[6:10])
    width, height = re.search(rb'<svg[^>]* width="(\d+)" height="(\d+)"', data).groups()
    return int(width), int(height)


def css_size(path):
    """How large a picture is meant to be seen: the screenshots are at 2x."""
    width, height = pixels(path)
    scale = 2 if path.parent.name == "screenshots" else 1
    return width / scale, height / scale
