"""Relative links and #anchors in the repository's markdown: python3 -B -m unittest discover -s tests -p 'test_*.py'."""

from pathlib import Path
import re
import subprocess
import unittest
from urllib.parse import unquote


ROOT = Path(__file__).resolve().parents[1]


def prose(path):
    """The text without code, where brackets are not links and # is not a heading."""
    text = re.sub(r"^( *)(```|~~~).*?^\1\2", "", path.read_text(), flags=re.DOTALL | re.MULTILINE)
    return text


def anchors(path):
    """Heading anchors as GitHub makes them, a repeated heading numbered."""
    seen, found = {}, set()
    for heading in re.findall(r"^#{1,6} +(.+?) *#*$", prose(path), flags=re.MULTILINE):
        heading = re.sub(r"!?\[([^\]]*)\]\([^)]*\)", r"\1", heading)
        slug = re.sub(r"[^\w\- ]", "", heading.lower()).replace(" ", "-")
        count = seen.get(slug, 0)
        seen[slug] = count + 1
        found.add(f"{slug}-{count}" if count else slug)
    return found | set(re.findall(r'<a (?:id|name)="([^"]+)"', path.read_text()))


def broken_links(path):
    text = re.sub(r"`[^`\n]*`", "", prose(path))
    for target in re.findall(r"\]\(<?([^)\s>]+)>?(?: \"[^\"]*\")?\)", text):
        if re.match(r"[a-z][a-z0-9+.-]*:", target):
            continue
        name, _, anchor = target.partition("#")
        file = (path.parent / unquote(name)).resolve() if name else path
        if not file.exists():
            yield f"{target}: no such file"
        elif anchor and file.suffix == ".md" and unquote(anchor) not in anchors(file):
            yield f"{target}: no such heading"


class DocsLinksTest(unittest.TestCase):
    def test_links_and_anchors_resolve(self):
        listed = subprocess.run(["git", "ls-files", "-z", "*.md", ":!third_party"],
                                cwd=ROOT, capture_output=True, text=True, check=True).stdout
        files = [ROOT / name for name in listed.split("\0") if name]
        self.assertIn(ROOT / "docs/user-guide.md", files)
        for path in files:
            if path.exists():
                with self.subTest(file=str(path.relative_to(ROOT))):
                    self.assertEqual(list(broken_links(path)), [])


if __name__ == "__main__":
    unittest.main()
