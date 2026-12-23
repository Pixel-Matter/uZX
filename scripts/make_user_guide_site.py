# /// script
# requires-python = ">=3.10"
# dependencies = ["markdown-it-py==4.4.0", "typst==0.15.2", "fonttools[woff]==4.60.1"]
# ///
"""Makes the Player's site: a home page, the user guide a page per chapter, and the guide's PDF.

Usage: uv run scripts/make_user_guide_site.py [-o FOLDER]
Then:  python3 -m http.server -d build/site
Or:    uv run scripts/make_user_guide_site.py --offline [-o ZIP]

--offline makes the copy that the Player carries for Help → User Guide, a zip for CMake's UZX_USER_GUIDE. Its pages
load nothing from the web: no visit counter and no logo. It has no PDF and no old addresses, and a still picture in
place of the animated one, which would be half of it.

The text comes from README.md and the guide's Markdown files as it is; GROUPS says which sections make which page.
The run stops with an error at a section of the guide that no page has, a link to a heading that doesn't exist, and
HTML in the text. A link to a file that isn't part of the site opens it on GitHub.

The environment says whose site it is; .github/workflows/pages.yml passes the repository variables of these names:
  SITE_URL        where it is published, such as https://pixelmatter.org/uZX/; the repository's own github.io address
                  if not set
  SITE_ANALYTICS  the Google Analytics tag that counts visits there, such as G-XXXXXXXXXX; no counter if not set
  SITE_LOGO       the address of the small mark above the Player's name in the menu, one color on nothing and 16 px high,
                  beside a link to the site's host; neither if not set

The addresses the site had before, a page for each Markdown file, lead to where their text is now.
"""

import argparse
from dataclasses import dataclass, field
from html import escape
import json
import os
from pathlib import Path
import re
import shutil
import tempfile
from urllib.parse import urlsplit

from fontTools.ttLib import TTFont

from guide_source import (CHAPTERS, DETECTION, DOCS, GITHUB, GUIDE, INSTALLATION, MARKDOWN, README, READING,
                          REPOSITORY, ROOT, css_size, local, online, parse, plain, player_version, sections)
import make_user_guide_pdf


OWNER, NAME = REPOSITORY.split("/")
SITE = (os.environ.get("SITE_URL") or f"https://{OWNER.lower()}.github.io/{NAME}").rstrip("/") + "/"
HOST = urlsplit(SITE).hostname
TAG = os.environ.get("SITE_ANALYTICS", "")
LOGO = os.environ.get("SITE_LOGO", "")
if not HOST or not re.fullmatch(r"(G-[A-Z0-9]+)?", TAG):
    raise SystemExit(f"SITE_URL {SITE!r} or SITE_ANALYTICS {TAG!r} is not what it should be")
PDF = "uZX-Player-User-Guide.pdf"
COVER = DOCS / "images/screenshots/cover.png"
STILL = DOCS / "images/screenshots/player-window.png"  # in place of the animated picture


@dataclass
class Page:
    """`parts` are the sections it is made of, each a file and a ## heading; a file alone is all of it."""
    address: str
    name: str  # in the menu, shorter than the heading where that is long
    parts: list
    text: list = field(default_factory=list)  # the parts' files and tokens
    title: str = ""
    contents: list = field(default_factory=list)


HOME = Page("index.html", "Overview", [(README, "What it shows"), (README, "What it plays"),
                                       (README, "What you can change"), (README, "μZX Studio"),
                                       (README, "Community"), (README, "Credits")])
GROUPS = {
    "Get started": [
        Page("guide/installation.html", "Installation", [(INSTALLATION, None)]),
        Page("guide/quick-start.html", "Quick Start", [(GUIDE, "Quick Start"), (GUIDE, "Conventions")]),
        Page("guide/concepts.html", "Concepts", [(GUIDE, "Concepts")]),
    ],
    "Use the Player": [
        Page("guide/play-a-tune.html", "Play a Tune", [(GUIDE, "Play a Tune")]),
        Page("guide/see-what-the-chip-plays.html", "See What the Chip Plays", [(GUIDE, "See What the Chip Plays")]),
        Page("guide/change-the-sound.html", "Change the Sound", [(GUIDE, "Change the Sound and Keep It")]),
        Page("guide/render-a-video.html", "Render a Video", [(GUIDE, "Render a Video")]),
        Page("guide/tuning-tables.html", "Tuning Tables", [(GUIDE, "Explore Tuning Tables")]),
    ],
    "Look it up": [
        Page("guide/window-reference.html", "Window Reference", [(GUIDE, "Window Reference")]),
        Page("guide/keyboard-and-mouse.html", "Keyboard and Mouse", [(GUIDE, "Keyboard and Mouse")]),
        Page("guide/file-formats.html", "File Formats", [(GUIDE, "File Formats")]),
        Page("guide/if-something-goes-wrong.html", "If Something Goes Wrong",
             [(GUIDE, "If Something Goes Wrong"), (README, "Known issues")]),
    ],
    "How it works": [
        Page("guide/detection.html", "Tempo, Tuning and Key", [(DETECTION, None)]),
        Page("guide/reading-psg-clips.html", "Reading PSG Clips", [(READING, None)]),
    ],
}
PAGES = [HOME, *(page for group in GROUPS.values() for page in group)]
LEFT_OUT = {"See Also"}  # of the guide: the menu has those links

# At the site's own address only, so a preview counts no visits.
ANALYTICS = "" if not TAG else """<!-- Google Analytics. It keeps cookies, but not in the EEA, the UK and Switzerland, where that takes a consent banner. -->
<script async src="https://www.googletagmanager.com/gtag/js?id=TAG"></script>
<script>
window.dataLayer = window.dataLayer || [];
function gtag() { dataLayer.push(arguments); }
gtag("consent", "default", { ad_storage: "denied", ad_user_data: "denied", ad_personalization: "denied", analytics_storage: "granted" });
gtag("consent", "default", { analytics_storage: "denied", region: [
  "AT", "BE", "BG", "HR", "CY", "CZ", "DK", "EE", "FI", "FR", "DE", "GR", "HU", "IE", "IT", "LV", "LT", "LU",
  "MT", "NL", "PL", "PT", "RO", "SK", "SI", "ES", "SE", "IS", "LI", "NO", "GB", "CH"] });
gtag("js", new Date());
if (location.hostname === "HOST") gtag("config", "TAG");
</script>""".replace("TAG", TAG).replace("HOST", HOST)

OWNER_LOGO = "" if not LOGO else (
    f'<a class="owner" href="https://{HOST}/"><img src="{escape(LOGO)}" height="16" alt="">{HOST.split(".")[0]}</a>\n')

# The menu is folded on a phone and always open beside the text; the page you are on is in view.
MENU_SCRIPT = """<script>
{
  const menu = document.querySelector(".menu"), wide = matchMedia("(min-width: 60rem)");
  (wide.onchange = () => { menu.open = wide.matches; })();
  if (wide.matches) menu.querySelector("[aria-current]")?.scrollIntoView({ block: "nearest" });
}
</script>"""


def collect():
    """Gives each page its text and heading, and returns where every anchor of the sources is on the site."""
    files = {path: parse(path) for path in (*CHAPTERS, README)}
    where, placed = {}, set()
    chapters = [plain(section[1]) for section in sections(files[GUIDE])[1:]]
    text = {(path, plain(section[1])): section for path in files for section in sections(files[path])[1:]}
    for page in PAGES:
        for number, (path, heading) in enumerate(page.parts):
            if heading is None:
                part = files[path]
                where[path, ""] = page.address
            else:
                part = text[path, heading]
                placed.add((path, heading))
            # The section a page opens with gives it its heading, and what is under it moves up with it.
            promote = heading is not None and number == 0 and page is not HOME
            for i, token in enumerate(part):
                if token.type not in ("heading_open", "heading_close"):
                    continue
                if promote:
                    token.tag = f"h{int(token.tag[1]) - 1}"
                if token.type == "heading_open":
                    anchor = token.meta["anchor"]
                    token.attrs["id"] = anchor
                    where[path, anchor] = page.address + ("" if token.tag == "h1" else f"#{anchor}")
                    if token.tag == "h1":
                        page.title = plain(part[i + 1])
                    elif token.tag == "h2":
                        page.contents.append((anchor, plain(part[i + 1])))
            page.text.append((path, part))
    for name in chapters:
        if name not in LEFT_OUT and (GUIDE, name) not in placed:
            raise ValueError(f"No page has the guide's section {name}: add it to GROUPS")
    where[GUIDE, ""] = "guide/quick-start.html"
    where[README, ""] = HOME.address
    return where


def relative(address, page):
    """A file of the site as a link from the page."""
    path, _, anchor = address.partition("#")
    if path == page:
        return f"#{anchor}" if anchor else Path(page).name
    if page == "404.html":  # shown at whatever address was asked for
        return SITE + address
    return os.path.relpath(path, Path(page).parent).replace(os.sep, "/") + (f"#{anchor}" if anchor else "")


def picture(path, alt, page, images, offline, eager=False):
    if offline and path.suffix == ".gif":
        path = STILL
    images.add(path)
    width, height = css_size(path)
    source = relative("images/" + path.name, page)
    still = ""
    if path.suffix == ".gif":  # for those who ask their system for less motion
        images.add(STILL)
        still = (f'<source srcset="{relative("images/" + STILL.name, page)}" '
                 'media="(prefers-reduced-motion: reduce)">')
    image = (f'<img src="{source}" width="{width:.0f}" height="{height:.0f}" alt="{escape(alt)}"'
             f'{"" if eager else " loading=lazy"}>')
    # The large ones are shown smaller than they are, so a click opens them whole.
    return f'<a class="picture" href="{source}"><picture>{still}{image}</picture></a>'


def body(page, where, images, offline):
    """The page's text as HTML."""
    out = []
    for path, tokens in page.text:
        for token in tokens:
            for child in token.children or []:
                if child.type == "link_open":
                    child.attrs["href"] = resolve(path, child.attrs["href"], page.address, where)
                elif child.type == "image":
                    child.type, child.content = "html_inline", picture(
                        local(path, child.attrs["src"])[0], child.content, page.address, images, offline)
            if token.type in ("table_open", "table_close"):
                opening = token.type == "table_open"
                token.type = "html_block"
                token.content = '<div class="table"><table>\n' if opening else "</table></div>\n"
            elif token.type == "fence":  # no line ends inside an --option
                token.type = "html_block"
                token.content = f"<pre><code>{re.sub(r'\S+', r'<span>\g<0></span>', escape(token.content))}</code></pre>\n"
        out.append(MARKDOWN.renderer.render(tokens, MARKDOWN.options, {}))
    return "".join(out)


def resolve(source, href, page, where):
    path, anchor = local(source, href)
    if path is None:
        return href
    if (path, anchor) in where:
        return relative(where[path, anchor], page)
    if path in CHAPTERS:
        raise ValueError(f"{source.name}: {href}: no such heading")
    return online(path, anchor)


def menu(page):
    def item(entry):
        if entry is not page:
            return f'<li><a href="{relative(entry.address, page.address)}">{entry.name}</a></li>'
        inside = "".join(f'<li><a href="#{anchor}">{escape(name)}</a></li>' for anchor, name in entry.contents)
        inside = f"<ul>{inside}</ul>" if inside and entry is not HOME else ""
        return f'<li><a href="{relative(entry.address, page.address)}" aria-current="page">{entry.name}</a>{inside}</li>'

    groups = "".join(f"<h2>{name}</h2><ul>{''.join(map(item, entries))}</ul>" for name, entries in GROUPS.items())
    return f"<ul>{item(HOME)}</ul>{groups}"


def step(page, by, label):
    """The page before or after in the guide."""
    if page not in PAGES or not 0 <= PAGES.index(page) + by < len(PAGES):
        return "<span></span>"
    other = PAGES[PAGES.index(page) + by]
    return (f'<a class="{label.lower()}" rel="{label.lower()[:4]}" href="{relative(other.address, page.address)}">'
            f"<small>{label}</small>{other.name}</a>")


def html(page, text, description, pdf_size, offline):
    here = page.address
    link = lambda address: relative(address, here)
    title = page.title if "μZX Player" in page.title else f"{page.title} · μZX Player"
    edit = "" if not page.parts else (
        f'<a href="{GITHUB}/edit/develop/{page.parts[0][0].relative_to(ROOT).as_posix()}">Improve this page</a>')
    canonical = SITE + ("" if page is HOME else here)
    pdf = "" if offline else f'<p><a href="{link(PDF)}">User Guide as a PDF</a> <small>{pdf_size}</small></p>\n'
    online_site = f'<a href="{canonical}">Latest version online</a>' if offline else f'<a href="https://{HOST}">{HOST}</a>'
    return f"""<!DOCTYPE html>
<html lang="en-GB">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{escape(title)}</title>
<meta name="description" content="{escape(description)}">
<link rel="canonical" href="{canonical}">
<meta property="og:site_name" content="μZX Player">
<meta property="og:type" content="website">
<meta property="og:title" content="{escape(title)}">
<meta property="og:description" content="{escape(description)}">
<meta property="og:url" content="{canonical}">
<meta property="og:image" content="{SITE}images/{COVER.name}">
<meta name="twitter:card" content="summary_large_image">
<meta name="color-scheme" content="light dark">
<link rel="icon" href="{link('images/icon_player_small.svg')}" type="image/svg+xml">
<link rel="preload" href="{link('fonts/Inter-Regular.woff2')}" as="font" type="font/woff2" crossorigin>
<link rel="stylesheet" href="{link('site.css')}">
{"" if offline else ANALYTICS}
</head>
<body>
<a class="skip" href="#text">Skip to the text</a>
<nav class="side" aria-label="User guide">
{"" if offline else OWNER_LOGO}<a class="brand" href="{link(HOME.address)}"><img src="{link('images/icon_player_small.svg')}" width="32" height="32" alt="">μZX Player</a>
<details class="menu"><summary>Menu</summary>
{menu(page)}
{pdf}</details>
{MENU_SCRIPT}
</nav>
<main id="text">
{text}
<nav class="steps" aria-label="Pages">{step(page, -1, "Previous")}{step(page, 1, "Next")}</nav>
<footer>
<span>Version {player_version()}</span>
<a href="{GITHUB}">GitHub</a>
{online_site}
{edit}
</footer>
</main>
</body>
</html>
"""


def redirect(target, anchors):
    """A page at an address the site had before. `anchors` says where the headings it had are now; one it doesn't
    name goes along to the target."""
    return f"""<!DOCTYPE html>
<html lang="en-GB">
<meta charset="utf-8">
<meta name="robots" content="noindex">
<title>Moved</title>
<script>
const now = {json.dumps(anchors)};
location.replace(now[decodeURIComponent(location.hash.slice(1))] || {json.dumps(target)} + location.hash);
</script>
<noscript><meta http-equiv="refresh" content="0; url={target}"></noscript>
<p>This page has moved: <a href="{target}">{target}</a></p>
</html>
"""


def old_addresses(where):
    """Jekyll made a page of each Markdown file: the guide's lead to its pages here, the rest to GitHub."""
    files = [ROOT / name for name in ("CHANGELOG.md", "AUTHOR.md", "AGENTS.md", "CONTRIBUTING.md", "LICENCE.md")]
    for path in (*files, *DOCS.rglob("*.md")):
        old = path.relative_to(ROOT).with_suffix(".html").as_posix().replace("docs/README.html", "docs/index.html")
        anchors = {anchor: relative(address, old) for (file, anchor), address in where.items() if file == path and anchor}
        yield old, redirect(relative(where[path, ""], old) if path in CHAPTERS else online(path, ""), anchors)


def summary(tokens):
    """The first paragraph, cut to what a search result shows."""
    text = next((plain(tokens[i + 1]) for i, token in enumerate(tokens)
                 if token.type == "paragraph_open" and plain(tokens[i + 1])), "")
    return text if len(text) <= 160 else text[:157].rsplit(" ", 1)[0] + "..."


def home(where, images, pdf_size, offline):
    """The README's opening, a way to each part of the guide, and what the README says of the Player."""
    intro = [token for token in sections(parse(README))[0] if token.type == "inline"]
    lead = next(token for token in intro if plain(token).startswith("μZX Player plays"))
    sessions = next(token for token in intro if plain(token).startswith("uZX Sessions"))
    HOME.title = "μZX Player: AY / YM Chiptune Player & Visualizer"
    show = lambda token: f"<p>{MARKDOWN.renderer.renderInline(token.children, MARKDOWN.options, {})}</p>"
    ways = "".join(f"<section><h3>{name}</h3><ul>" + "".join(
        f'<li><a href="{page.address}">{page.name}</a></li>' for page in pages) + "</ul></section>"
        for name, pages in GROUPS.items())
    download = "" if offline else (
        f'<a class="button" href="{GITHUB}/releases?q=player-v&amp;expanded=true">Download</a>\n')
    pdf = "" if offline else f'\n<a class="button quiet" href="{PDF}">User Guide PDF <small>{pdf_size}</small></a>'
    text = f"""<header class="hero">
<h1>μZX Player</h1>
<p class="tagline">See what the chip plays</p>
{show(lead)}
<p class="actions">{download}<a class="button quiet" href="guide/quick-start.html">Quick Start</a>{pdf}</p>
</header>
{picture(DOCS / "uzx-player.gif", "μZX Player playing a tune", HOME.address, images, offline, eager=True)}
{show(sessions)}
<h2>User Guide</h2>
<div class="ways">{ways}</div>
{body(HOME, where, images, offline)}"""
    return text, plain(lead)


def fonts(folder):
    folder.mkdir()
    for name in ("Inter-Regular", "Inter-Bold", "IosevkaFixed-Regular"):
        font = TTFont(ROOT / f"resources/fonts/{name}.ttf")
        font.flavor = "woff2"
        font.save(folder / f"{name}.woff2")


def make(folder, offline=False):
    where, images = collect(), {ROOT / "resources/icon_player_small.svg"}
    if folder.exists():
        if not (folder / "site.css").exists():
            raise SystemExit(f"{folder} is not a site this script made: give it another folder")
        shutil.rmtree(folder)
    folder.mkdir(parents=True)
    pdf_size = ""
    if not offline:
        images.add(COVER)
        make_user_guide_pdf.make(folder / PDF)
        pdf_size = f"{(folder / PDF).stat().st_size / 1e6:.0f} MB"

    pages = {}
    for page in PAGES:
        text, description = home(where, images, pdf_size, offline) if page is HOME else (
            body(page, where, images, offline), summary(page.text[0][1]))
        pages[page.address] = html(page, text, description, pdf_size, offline)
    if not offline:
        lost = Page("404.html", "", [], title="Page not found")
        pages[lost.address] = html(lost, "<h1>Page not found</h1><p>The page has moved or never was. "
                                         "The menu has everything the site does.</p>", "", pdf_size, offline)
        pages |= dict(old_addresses(where))
    for address, text in pages.items():
        (folder / address).parent.mkdir(parents=True, exist_ok=True)
        (folder / address).write_text(text, encoding="utf-8")

    (folder / "images").mkdir()
    if len({path.name for path in images}) != len(images):
        raise ValueError("Two pictures have the same file name")
    for path in images:
        shutil.copyfile(path, folder / "images" / path.name)
    fonts(folder / "fonts")
    shutil.copyfile(ROOT / "scripts/user_guide_site.css", folder / "site.css")


def make_zip(output):
    with tempfile.TemporaryDirectory() as temporary:
        make(Path(temporary) / "guide", offline=True)
        output.parent.mkdir(parents=True, exist_ok=True)
        output.unlink(missing_ok=True)
        made = shutil.make_archive(Path(temporary) / "zip", "zip", Path(temporary) / "guide")
        shutil.move(made, output)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--offline", action="store_true", help="make the zip that the Player carries")
    parser.add_argument("-o", "--output", type=Path, help="build/site, or build/user-guide.zip with --offline")
    options = parser.parse_args()
    if options.offline:
        output = options.output or ROOT / "build/user-guide.zip"
        make_zip(output)
    else:
        output = options.output or ROOT / "build/site"
        make(output)
    print(f"Wrote {output}")


if __name__ == "__main__":
    main()
