"""The user guide as a PDF: a broken link between its chapters or Markdown it can't print fails the run."""

from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which("uv"), "uv fetches the generator's packages")
class UserGuidePdfTest(unittest.TestCase):
    def test_pdf_is_made(self):
        with tempfile.TemporaryDirectory() as folder:
            pdf = Path(folder) / "guide.pdf"
            run = subprocess.run(["uv", "run", ROOT / "scripts/make_user_guide_pdf.py", "-o", pdf],
                                 capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stderr)
            self.assertTrue(pdf.read_bytes().startswith(b"%PDF-"))


if __name__ == "__main__":
    unittest.main()
