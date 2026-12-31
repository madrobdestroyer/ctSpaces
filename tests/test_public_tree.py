"""Synthetic, in-memory regressions for the public snapshot review."""
import hashlib
import importlib.util
from pathlib import Path
import unittest
from unittest.mock import patch


SPEC = importlib.util.spec_from_file_location(
    "public_tree", Path(__file__).resolve().parents[1] / "tools" / "check_public_tree.py")
guard = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(guard)


class PublicTreeTests(unittest.TestCase):
    def test_reviewed_archives(self):
        safe = b"synthetic fixture"
        with patch.dict(guard.APPROVED_ARCHIVES, {"sample.7z": hashlib.sha256(safe).hexdigest()}):
            self.assertIsNone(guard.review("sample.7z", safe))
            self.assertTrue(guard.review("sample.7z", safe + b"changed"))
            self.assertTrue(guard.review("other.7z", safe))

    def test_private_files_and_disguised_archives(self):
        for path in ("exports/test.ctsetup", "copy/Local State", "x/Default/Cookies",
                     "logs/network.har", ".env.local", "share.ZIP", "key.PFX",
                     "site/ctSpaces-client-notes.txt", "Sites/demo/file.txt",
                     ".ctspaces-private/private.data", "copy.dpapi", "signing.p8"):
            with self.subTest(path=path):
                self.assertTrue(guard.review(path, b"sample"))
        for prefix in (b"7z\xbc\xaf\x27\x1c", b"PK\x03\x04", b"SQLite format 3\0", b"MZ"):
            self.assertTrue(guard.review("readme.md", prefix + b"payload"))

    def test_text_examples(self):
        for sample in (r"C:" + r"\Users" + "\\example\\model", "/home" + "/demo/model",
                       "developer" + "@example.org", "api_key=" + "a" * 32,
                       "ghp" + "_" + "b" * 32):
            for encoding in ("utf-8", "utf-16"):
                self.assertTrue(guard.review("tool.json", sample.encode(encoding)))
        self.assertIsNone(guard.review("test.cpp", b"user@example.test"))
        self.assertIsNone(guard.review("sample.json", br"C:\Tools\Speech\model"))


if __name__ == "__main__":
    unittest.main()
