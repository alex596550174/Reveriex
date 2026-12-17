"""测试补字字体打包与校验脚本（纯离线、不触网、不写远端）。
Test deterministic fallback font pack builder and verifier completely offline."""
import hashlib
import json
import pathlib
import sys
import tempfile
import unittest
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import build_font_packs


class BuildFontPacksTest(unittest.TestCase):
    def test_repository_manifest_verifies_and_matches_deterministic_zip(self):
        records, packs = build_font_packs.read_font_packs_manifest(ROOT)
        self.assertGreaterEqual(len(records), 1)
        latin = next(r for r in records if r["id"] == "chill-extension")
        self.assertEqual(latin["name"], "ChillDuanHeiSong-Ext.otf")
        self.assertEqual(latin["path"], "assets/fonts/ChillDuanHeiSong-Ext.otf")
        self.assertEqual(latin["license_path"], "assets/fonts/CHILLDUANHEISONG-OFL.txt")
        self.assertEqual(latin["role"], "system-fallback")
        self.assertEqual(latin["zip_name"], "PicoNano-font-chill-extension.zip")

        raw_zip = packs["PicoNano-font-chill-extension.zip"]
        self.assertEqual(len(raw_zip), latin["zip_size"])
        self.assertEqual(hashlib.sha256(raw_zip).hexdigest(), latin["zip_sha256"])

        with tempfile.TemporaryDirectory() as tmp:
            out_zip = pathlib.Path(tmp) / "pack.zip"
            out_zip.write_bytes(raw_zip)
            with zipfile.ZipFile(out_zip) as zf:
                names = sorted(zf.namelist())
                self.assertEqual(names, ["CHILLDUANHEISONG-OFL.txt", "ChillDuanHeiSong-Ext.otf"])
                self.assertEqual(
                    hashlib.sha256(zf.read("ChillDuanHeiSong-Ext.otf")).hexdigest(),
                    latin["sha256"],
                )
                self.assertEqual(
                    hashlib.sha256(zf.read("CHILLDUANHEISONG-OFL.txt")).hexdigest(),
                    latin["license_sha256"],
                )

    def test_manifest_detects_checksum_tampering(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            fonts = root / "assets/fonts"
            fonts.mkdir(parents=True)
            (fonts / "ChillDuanHeiSong-Ext.otf").write_bytes(b"\x00\x01\x00\x00fake-sfnt-data")
            (fonts / "CHILLDUANHEISONG-OFL.txt").write_text("ChillDuanHeiSong License\n", encoding="utf-8")
            doc, _ = build_font_packs.write_manifest(root)
            self.assertEqual(len(doc["fonts"]), 1)

            # Tamper with font bytes -> verification must fail.
            (fonts / "ChillDuanHeiSong-Ext.otf").write_bytes(b"\x00\x01\x00\x00tampered")
            with self.assertRaises(ValueError):
                build_font_packs.read_font_packs_manifest(root)

            # Tamper with manifest path traversal -> verification must fail.
            bad = json.loads((root / build_font_packs.MANIFEST_REL).read_text(encoding="utf-8"))
            bad["fonts"][0]["path"] = "assets/fonts/../secret.ttf"
            (root / build_font_packs.MANIFEST_REL).write_text(json.dumps(bad), encoding="utf-8")
            with self.assertRaises(ValueError):
                build_font_packs.read_font_packs_manifest(root)


if __name__ == "__main__":
    unittest.main()
