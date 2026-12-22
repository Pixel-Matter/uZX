# /// script
# requires-python = ">=3.10"
# dependencies = ["markdown-it-py==4.4.0", "typst==0.15.2"]
# ///
"""Makes one PDF of the μZX Player User Guide and the pages it relies on.

Usage: uv run scripts/make_user_guide_pdf.py [-o FILE]

The text comes from the Markdown files in CHAPTERS as it is, so there is nothing to edit here when they change.
Links between them jump inside the PDF, and links to any other file of the repository open it on GitHub. A link to
a heading that doesn't exist, or Markdown the converter doesn't know, stops the run with an error.

uv fetches the two packages; Typst sets the pages, with the app's own fonts from resources/fonts.
"""

import argparse
import json
from pathlib import Path
import re
import struct
from urllib.parse import unquote

from markdown_it import MarkdownIt
import typst


ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / "docs"
GUIDE = DOCS / "user-guide.md"
CHAPTERS = (DOCS / "installation.md", GUIDE, DOCS / "detection.md", DOCS / "psg-visualization.md")
ONLINE = "https://github.com/Pixel-Matter/uZX/blob/develop/"

TEXT_WIDTH, MAX_HEIGHT = 482, 560  # of a picture, in points: A4 less its margins, and room for a heading and text
STYLE = r"""
#let accent = rgb("#0b6e9e")
#set document(title: title)
#set page(paper: "a4", margin: (x: 56.6pt, top: 62pt, bottom: 62pt))
#set text(font: ("Inter", "Iosevka Fixed", "DejaVu Sans Mono"),  // the last, Typst's own, has the ⚠
          size: 9.5pt, lang: "en", region: "GB")
#set par(leading: 0.62em, spacing: 1.05em)
#set list(indent: 4pt, spacing: 0.75em)
#set enum(indent: 4pt, spacing: 0.75em)
#set table(stroke: (x, y) => (bottom: 0.5pt + luma(200)), inset: (x: 5pt, y: 5pt), align: left)
#set table.cell(breakable: false)
#show table: set text(size: 8.5pt)
#show table: set par(leading: 0.55em)
#show table.cell.where(y: 0): strong
#show link: set text(fill: accent)
#show heading: set block(sticky: true)
#show heading.where(level: 1): set text(size: 19pt)
#show heading.where(level: 1): set block(above: 28pt, below: 13pt)
#show heading.where(level: 2): set text(size: 13.5pt)
#show heading.where(level: 2): set block(above: 20pt, below: 10pt)
#show heading.where(level: 3): set text(size: 11pt)
#show heading.where(level: 3): set block(above: 15pt, below: 8pt)
#show raw: set text(font: ("Iosevka Fixed", "DejaVu Sans Mono"), size: 1.08em / 0.8)
#show raw.where(block: false): highlight.with(fill: luma(238), extent: 1.5pt, radius: 2pt)
#show raw.where(block: true): block.with(fill: luma(244), inset: 8pt, radius: 3pt, width: 100%)
#show outline.entry.where(level: 1): set text(weight: "bold")
#show outline.entry.where(level: 1): set block(above: 1.1em)
#let picture(..args) = block(sticky: true, above: 14pt, below: 10pt, image(..args))
"""


def slug(heading):
    """A heading's anchor as GitHub makes it."""
    return re.sub(r"[^\w\- ]", "", heading.lower()).replace(" ", "-")


def string(text):
    """A Typst string, which takes any other character as it is; JSON's \\u escapes are not Typst's."""
    return json.dumps(text, ensure_ascii=False)


def pixels(path):
    data = path.read_bytes()
    if path.suffix == ".png":
        return struct.unpack(">II", data[16:24])
    if path.suffix == ".gif":
        return struct.unpack("<HH", data[6:10])
    width, height = re.search(rb'<svg[^>]* width="(\d+)" height="(\d+)"', data).groups()
    return int(width), int(height)


def picture(path, alt):
    width, height = pixels(path)
    scale = 0.385 if path.parent.name == "screenshots" else 0.77  # screenshots are at 2x
    scale = min(scale, TEXT_WIDTH / width, MAX_HEIGHT / height)
    return f"#picture({string('/' + path.relative_to(ROOT).as_posix())}, width: {width * scale:.1f}pt, alt: {string(alt)})"


class Page:
    """One Markdown file as Typst markup. Its headings are labelled `file.md#anchor`, its first one `file.md` too."""

    def __init__(self, path, promote=0):
        self.path, self.promote, self.anchors = path, promote, {}

    def blocks(self, tokens):
        """Markdown-it lists the blocks flat, with an _open and a _close around what is inside."""
        out, i = [], 0
        while i < len(tokens):
            token, end = tokens[i], i
            if token.nesting == 1:
                end = next(j for j in range(i + 1, len(tokens))
                           if tokens[j].nesting == -1 and tokens[j].level == token.level)
            out.append(getattr(self, token.type.removesuffix("_open"))(token, tokens[i + 1:end]))
            i = end + 1
        return "\n\n".join(out)

    def heading(self, token, inside):
        anchor = slug(plain(inside[0]))
        repeat = self.anchors.get(anchor, 0)
        self.anchors[anchor] = repeat + 1
        label = f"{self.path.name}#{anchor}" + (f"-{repeat}" if repeat else "")
        first = f'#metadata(none)#label("{self.path.name}")\n' if len(self.anchors) == 1 and self.path != GUIDE else ""
        level = int(token.tag[1]) - self.promote
        return f"{first}#heading(level: {level})[{self.inline(inside[0])}]#label({string(label)})"

    def paragraph(self, token, inside):
        return self.inline(inside[0])

    def bullet_list(self, token, inside):
        return f"#list{self.items(inside)}"

    def ordered_list(self, token, inside):
        return f"#enum(start: {token.attrs.get('start', 1)}){self.items(inside)}"

    def items(self, tokens):
        return "".join(f"[{self.blocks(item)}]" for item in children(tokens))

    def table(self, token, inside):
        rows = [[self.inline(cell[0]) for cell in children(row)] for part in children(inside) for row in children(part)]
        lengths = [max(len(plain(cell[0])) for cell in column) for column in
                   zip(*(children(row) for part in children(inside) for row in children(part)))]
        # Short columns are as wide as their text; the long ones share the rest by how much they hold.
        columns = ", ".join("auto" if length <= 24 else f"{min(length, 120)}fr" for length in lengths)
        cells = ["".join(f"[{cell}]" for cell in row) for row in rows]
        return f"#table(columns: ({columns},), table.header{cells[0]}, " + ", ".join(
            f"[{cell}]" for row in rows[1:] for cell in row) + ")"

    def fence(self, token, inside):
        return f"#raw(block: true, {string(token.content.rstrip())})"

    def html_block(self, token, inside):
        """A comment, or a picture with a width for GitHub, which Markdown can't give it."""
        if token.content.startswith("<!--"):
            return ""
        if match := re.fullmatch(r'<img src="([^"]+)" width="\d+" alt="([^"]*)">', token.content.strip()):
            return picture((self.path.parent / unquote(match[1])).resolve(), match[2])
        raise ValueError(f"{self.path.name}: HTML in the text: {token.content}")

    def inline(self, token):
        out = []
        for child in token.children:
            match child.type:
                case "text":
                    out.append(f"#{string(child.content)};")
                case "code_inline":
                    out.append(f"#raw({string(child.content)});")
                case "softbreak":
                    out.append(" ")
                case "strong_open":
                    out.append("#strong[")
                case "em_open":
                    out.append("#emph[")
                case "link_open":
                    out.append(f"#link({self.target(child.attrs['href'])})[")
                case "strong_close" | "em_close" | "link_close":
                    out.append("];")
                case "image":
                    out.append(picture((self.path.parent / unquote(child.attrs["src"])).resolve(), child.content))
                case _:
                    raise ValueError(f"{self.path.name}: no way to print {child.type}: {token.content}")
        return "".join(out)

    def target(self, href):
        if re.match(r"[a-z]+:", href):
            return string(href)
        name, _, anchor = href.partition("#")
        path = (self.path.parent / unquote(name)).resolve() if name else self.path
        if path in CHAPTERS:
            return f"label({string(path.name + ('#' + unquote(anchor) if anchor else ''))})"
        return string(ONLINE + path.relative_to(ROOT).as_posix().replace(" ", "%20") + ("#" + anchor if anchor else ""))


def children(tokens):
    """What each of the blocks side by side in `tokens` holds."""
    out, start = [], None
    for i, token in enumerate(tokens):
        if token.level == tokens[0].level:
            if token.nesting == 1:
                start = i + 1
            else:
                out.append(tokens[start:i])
    return out


def plain(inline):
    return "".join(child.content for child in inline.children if child.type in ("text", "code_inline"))


def book():
    parser = MarkdownIt("commonmark").enable("table")
    version = re.search(r'UZX_PLAYER_VERSION "([^"]+)"', (ROOT / "versions.cmake").read_text())[1]
    front, body = "", []
    for path in CHAPTERS:
        tokens = parser.parse(path.read_text(encoding="utf-8"))
        page = Page(path, promote=path == GUIDE)
        if path == GUIDE:
            # The guide's title, cover and opening make the title page; its list of sections gives way to the contents.
            first = next(i for i, token in enumerate(tokens) if token.type == "heading_open" and token.tag == "h2")
            opening = tokens[:first]
            title = opening[1].content
            contents = next(i for i, token in enumerate(opening) if token.type == "bullet_list_open")
            front = page.blocks(opening[3:contents])
            tokens = tokens[first:]
        body.append(page.blocks(tokens))

    title = title.replace("μZX", "μZX Player")
    return "\n".join((
        f"#let title = {string(title)}", STYLE,
        f'#text(size: 30pt, weight: "bold", title)#label("{GUIDE.name}")\n',
        f"#text(size: 12pt, fill: luma(90))[Version {version}, #datetime.today().display(\"[month repr:long] [year]\")]\n",
        front, "#pagebreak()", "#heading(level: 1, outlined: false)[Contents]",
        "#text(size: 8.5pt, columns(2, outline(title: none, depth: 2)))",
        '#set page(numbering: "1", footer: context [#set text(size: 8pt, fill: luma(90))\n'
        '#title #h(1fr) #counter(page).display()])',
        "\n\n#pagebreak(weak: true)\n\n".join(body)))


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("-o", "--output", type=Path, default=ROOT / "build/uZX Player User Guide.pdf")
    output = parser.parse_args().output
    output.parent.mkdir(parents=True, exist_ok=True)
    typst.compile(book().encode(), output=str(output), root=str(ROOT), font_paths=[str(ROOT / "resources/fonts")],
                  ignore_system_fonts=True)
    print(f"Wrote {output}")


if __name__ == "__main__":
    main()
