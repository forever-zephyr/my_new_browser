"""SDK transport checks using a temporary copy of the Windows build input.

An upstream SDK transported by this test is never published as a source SDK.
"""
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from unittest import TestCase, main
from zipfile import ZipFile

sys.path.insert(0, "ci")
from engine_build import check_compatibility
from engine_sdk import ARCHIVE, EXCLUDED, LOCK, check_profile, digest, export_sdk, install_sdk, validate_sdk, verify_metadata


class EngineTests(TestCase):
    def test_versions(self):
        compat = {"chromium_checkout": "refs/tags/"+LOCK["chromium_version"],
                  "depot_tools_checkout": LOCK["depot_tools"]}
        check_compatibility(compat)
        for key in compat:
            with self.assertRaises(ValueError):
                check_compatibility({**compat, key: "different"})

    def test_profile(self):
        if LOCK.get("enable_backup_ref_ptr_instance_tracer") is not False:
            self.skipTest("Original SDK uses the upstream defaults")
        off = "enable_backup_ref_ptr_instance_tracer = false\n"
        check_profile(off)
        for args in ("", off+off, off.replace("false","true"), off+"enable_backup_ref_ptr_support=false"):
            with self.assertRaisesRegex(ValueError,"pointer tracking"):
                check_profile(args)

    def test_transport(self):
        source = Path("cef")
        validate_sdk(source)
        with TemporaryDirectory() as tmp:
            base = Path(tmp)
            args = base/"args.gn"
            args.write_bytes((source/"args.gn").read_bytes())
            sdk = base/"transport"
            export_sdk(source, sdk, args)
            meta = json.loads((sdk/"source-sdk.json").read_text())
            archive = sdk/ARCHIVE
            for key, value in [("inputs", {}), ("repository", "different/repo"),
                               ("commit","invalid"), ("build","not-a-run")]:
                with self.assertRaises(ValueError):
                    verify_metadata({**meta, key: value})
            with self.assertRaisesRegex(ValueError, "SHA-256 mismatch"):
                install_sdk(archive, {**meta, "sha256": "0"*64}, base/"bad")
            self.assertFalse((base/"bad").exists())
            with ZipFile(archive) as z:
                self.assertFalse(EXCLUDED.intersection(Path(n).name.lower() for n in z.namelist()))
            installed = base/"roundtrip"
            install_sdk(archive, meta, installed)
            for filename in ("Release/libcef.dll","Release/bootstrap.exe","Resources/resources.pak"):
                self.assertEqual(digest(source/filename),digest(installed/filename))
            header = installed/"include/cef_version.h"
            original = header.read_text()
            header.write_text(original.replace(LOCK["cef"], "0"*40))
            with self.assertRaisesRegex(ValueError, "commit"):
                validate_sdk(installed)
            header.write_text(original)
            (installed/"Release/bootstrap.exe").unlink()
            with self.assertRaisesRegex(ValueError, "bootstrap.exe"):
                validate_sdk(installed)


if __name__ == "__main__":
    main(verbosity=2)
