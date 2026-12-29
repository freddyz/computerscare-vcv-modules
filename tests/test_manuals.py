"""Offline checks for the Markdown links and images used by the Library."""
import json
from pathlib import Path
import posixpath
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
MANUAL = ROOT / "manual"
MANIFEST = json.loads((ROOT / "plugin.json").read_text())
LIBRARY = "https://library.vcvrack.com/" + MANIFEST["slug"]
PAGES = {m["slug"] + ".md" for m in MANIFEST["modules"] if not m.get("hidden")}


def prose(text):
    text = re.sub(r"(?ms)^ *(`{3,}|~{3,})[^\n]*\n.*?^ *\1 *$", "", text)
    return re.sub(r"`[^`\n]*`", "", text)


def links(text):
    return re.findall(r"(!?)\[[^\]\n]*\]\(([^)]+)\)", prose(text))


class ManualsTest(unittest.TestCase):
    def test_pages_and_rack_urls(self):
        self.assertEqual({p.name for p in MANUAL.glob("*.md")}, PAGES | {"plugin.md"})
        self.assertEqual(MANIFEST["manualUrl"], LIBRARY + "#manual")
        for module in MANIFEST["modules"]:
            if module.get("hidden"):
                continue
            self.assertEqual(module["manualUrl"], LIBRARY + "/" + module["slug"] + "#manual")

    def test_indexes(self):
        self.assertEqual({url for _, url in links((MANUAL / "plugin.md").read_text())}, PAGES)
        readme = {url for _, url in links((ROOT / "README.MD").read_text())}
        self.assertIn("./manual/plugin.md", readme)
        for module in MANIFEST["modules"]:
            if not module.get("hidden"):
                self.assertIn("./manual/" + module["slug"] + ".md", readme)

    def test_markdown_and_assets(self):
        images = {p.relative_to(MANUAL).as_posix() for p in (MANUAL / "images").rglob("*") if p.is_file()}
        used = set()
        for page in sorted(MANUAL.glob("*.md")):
            text = page.read_text()
            self.assertTrue(text.strip(), page.name)
            if page.name in PAGES:
                self.assertTrue(any(image for image, _ in links(text)), f"Missing panel image in {page.name}")
            self.assertNotRegex(prose(text), r"</?[A-Za-z][^>]*>", page.name)
            for image, url in links(text):
                if not image and url.startswith(("https://", "http://")):
                    continue
                path = posixpath.normpath(url.split("#")[0])
                if image:
                    self.assertIn(path, images, page.name)
                    used.add(path)
                else:
                    self.assertIn(path, PAGES | {"plugin.md"}, page.name)
        self.assertEqual(images, used)

    def test_github_links(self):
        for page in [ROOT / "README.MD", *sorted((ROOT / "doc").glob("*.md"))]:
            for _, url in links(page.read_text()):
                if not url.startswith(("https://", "http://")):
                    self.assertTrue((page.parent / url.split("#")[0]).is_file(), (page.name, url))


if __name__ == "__main__":
    unittest.main()
