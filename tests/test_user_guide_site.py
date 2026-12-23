"""The site's pages: whole links, pictures and menu, one Analytics tag on each, and no old address lost."""

from html.parser import HTMLParser
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest
import zipfile
from urllib.parse import unquote


ROOT = Path(__file__).resolve().parents[1]
SITE = "https://example.org/player/"


class Html(HTMLParser):
    def __init__(self, path):
        super().__init__()
        self.links, self.ids, self.headings, self.no_alt = [], [], [], 0
        self.feed(path.read_text(encoding="utf-8"))

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        self.links += [attrs[name] for name in ("href", "src", "srcset") if name in attrs]
        self.ids += [attrs["id"]] if "id" in attrs else []
        self.headings += [tag] if re.fullmatch("h[1-6]", tag) else []
        self.no_alt += tag == "img" and "alt" not in attrs


@unittest.skipUnless(shutil.which("uv"), "uv fetches the generator's packages")
class UserGuideSiteTest(unittest.TestCase):
    @staticmethod
    def make(folder, *options, **variables):
        environment = {name: value for name, value in os.environ.items() if not name.startswith("SITE_")}
        run = subprocess.run(["uv", "run", ROOT / "scripts/make_user_guide_site.py", "-o", folder, *options],
                             capture_output=True, text=True, env=environment | variables)
        if run.returncode:
            raise AssertionError(run.stderr)

    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temporary.cleanup)
        cls.site = Path(cls.temporary.name).resolve() / "site"
        cls.make(cls.site, SITE_URL=SITE.rstrip("/"), SITE_ANALYTICS="G-TEST",
                 SITE_LOGO="https://example.org/logo.svg")
        cls.files = {path: Html(path) for path in cls.site.rglob("*.html")}
        cls.moved = {path for path in cls.files if "<title>Moved</title>" in path.read_text()}
        cls.pages = {path: html for path, html in cls.files.items() if path not in cls.moved}

    def missing(self, page, link):
        if link.startswith(SITE):
            page, link = self.site / "index.html", link.removeprefix(SITE) or "index.html"
        if re.match("[a-z]+:", link):
            return False
        name, _, anchor = link.partition("#")
        file = (page.parent / unquote(name)).resolve() if name else page
        return not file.is_file() or (anchor and unquote(anchor) not in self.files[file].ids)

    def test_links_lead_somewhere(self):
        for path, html in self.files.items():
            with self.subTest(page=str(path.relative_to(self.site))):
                self.assertEqual([link for link in html.links if self.missing(path, link)], [])

    def test_every_page_counts_visits_once(self):
        for path in self.pages:
            with self.subTest(page=path.name):
                self.assertEqual(path.read_text().count('"example.org") gtag("config", "G-TEST")'), 1)

    def test_every_page_has_the_logo(self):
        for path, html in self.pages.items():
            with self.subTest(page=path.name):
                self.assertEqual(html.links.count("https://example.org/logo.svg"), 1)

    def test_a_fork_has_its_own_address_no_counter_and_no_logo(self):
        fork = Path(self.temporary.name) / "fork"
        self.make(fork, GITHUB_REPOSITORY="Someone/uZX-fork", SITE_URL="", SITE_ANALYTICS="", SITE_LOGO="")
        home = (fork / "index.html").read_text()
        self.assertIn('<link rel="canonical" href="https://someone.github.io/uZX-fork/">', home)
        self.assertIn('href="https://github.com/Someone/uZX-fork/releases', home)
        for path in fork.rglob("*.html"):
            self.assertNotIn("googletagmanager", path.read_text())
            self.assertNotIn('class="owner"', path.read_text())

    def test_the_offline_copy_is_whole_and_loads_nothing_from_the_web(self):
        archive, folder = (Path(self.temporary.name).resolve() / name for name in ("guide.zip", "offline"))
        self.make(archive, "--offline", SITE_URL=SITE, SITE_ANALYTICS="G-TEST", SITE_LOGO="https://example.org/logo.svg")
        with zipfile.ZipFile(archive) as content:
            content.extractall(folder)
        self.assertTrue((folder / "guide/quick-start.html").is_file())  # the page the Player opens, see UserGuide.cpp
        self.assertEqual([*folder.rglob("*.pdf"), *folder.rglob("*.gif")], [])
        pages = {path: Html(path) for path in folder.rglob("*.html")}
        for path, html in pages.items():
            text = path.read_text(encoding="utf-8")
            with self.subTest(page=str(path.relative_to(folder))):
                self.assertNotRegex(text, r'(src|srcset)="https?:|<link rel="(stylesheet|preload|icon)" href="https?:')
                self.assertNotIn("googletagmanager", text)
                self.assertIn("Latest version online", text)
                for link in html.links:
                    if re.match("[a-z]+:", link):
                        continue
                    name, _, anchor = link.partition("#")
                    file = (path.parent / unquote(name)).resolve() if name else path
                    self.assertTrue(file.is_file(), link)
                    self.assertTrue(not anchor or unquote(anchor) in pages[file].ids, link)

    def test_pages_are_well_made(self):
        for path, html in self.pages.items():
            with self.subTest(page=path.name):
                self.assertEqual(html.headings.count("h1"), 1)
                self.assertEqual(len(html.ids), len(set(html.ids)))
                self.assertEqual(html.no_alt, 0)

    def test_old_addresses_lead_to_the_new_ones(self):
        old = {path.relative_to(self.site).as_posix() for path in self.moved}
        self.assertLessEqual({"docs/index.html", "docs/user-guide.html", "docs/installation.html",
                              "docs/psg-visualization.html", "docs/design/tuning.html", "CHANGELOG.html"}, old)
        for path in self.moved:
            anchors = json.loads(re.search("^const now = (.*);$", path.read_text(), re.MULTILINE)[1])
            with self.subTest(page=str(path.relative_to(self.site))):
                self.assertEqual([link for link in anchors.values() if self.missing(path, link)], [])


if __name__ == "__main__":
    unittest.main()
