"""Check rejection before a malformed reference or archive reaches a build."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, "ci")
from engine_image import checked_reference, verify


class Images(unittest.TestCase):
    def test_digest_only(self):
        sha = "sha256:"+"1"*64
        ref = "account/engine@"+sha
        self.assertEqual(checked_reference(ref), "docker.io/"+ref)
        for value in ("account/engine:latest", "account/engine@"+sha[:-1],
                      "-v/engine@"+sha, "localhost:5000/x@"+sha,
                      "elsewhere.example/owner/repo@"+sha, ref+"\n"):
            with self.assertRaises(ValueError):
                checked_reference(value)

    def test_corruption(self):
        import os
        from engine_image import PLATFORMS
        platform = os.environ["PLATFORM"]
        payload = Path("roundtrip")
        for file in PLATFORMS[platform]:
            path = payload/file
            with path.open("ab") as stream:
                stream.write(b"!")
            with self.assertRaisesRegex(ValueError, "digest mismatch"):
                verify(payload, platform)
            with path.open("rb+") as stream:
                stream.truncate(path.stat().st_size-1)
        verify(payload, platform)


if __name__ == "__main__":
    unittest.main()
