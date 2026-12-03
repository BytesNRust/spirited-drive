"""APK packaging must stay opt-in and contain only the engine's assets."""
import importlib.util
from pathlib import Path
import tempfile
import unittest
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("package_android", ROOT / "tools/package_android.py")
package = importlib.util.module_from_spec(spec)
spec.loader.exec_module(package)


class AndroidPackageTest(unittest.TestCase):
    def test_stock_manifest_does_not_enable_classic_mapping(self):
        with tempfile.TemporaryDirectory() as temp:
            dest = Path(temp) / "AndroidManifest.xml"
            package.manifest(ROOT / "android/app/AndroidManifest.xml", dest, "0.13.1-test", False)
            tree = ET.parse(dest)
            app = tree.find("application")
            self.assertEqual(app.find("meta-data").get(package.ANDROID + "value"), "false")
            self.assertEqual(tree.getroot().get(package.ANDROID + "versionName"), "0.13.1-test")
            package.manifest(ROOT / "android/app/AndroidManifest.xml", dest, "0.13.1-test", True)
            self.assertEqual(ET.parse(dest).find("application/meta-data").get(package.ANDROID + "value"), "true")

    def test_copy_ignores_sibling_original_and_signing_key(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / "data").mkdir()
            (root / "data/own.txt").write_text("Engine-owned test fixture")
            (root / "original").mkdir()
            (root / "original/not-for-packaging.txt").write_text("Not an asset")
            (root / "debug.keystore").write_text("Not an asset")
            digest = package.engine_assets(root / "data", root / "out")
            self.assertEqual([p.name for p in (root / "out").iterdir()], ["own.txt"])
            (root / "data/own.txt").write_text("Updated engine-owned fixture")
            self.assertNotEqual(digest, package.engine_assets(root / "data", root / "out"))

    def test_asset_symlink_cannot_pull_in_external_files(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / "data").mkdir()
            (root / "outside.txt").write_text("Outside asset tree")
            try:
                (root / "data/link.txt").symlink_to(root / "outside.txt")
            except (OSError, NotImplementedError):
                self.skipTest("Symlinks unavailable on this host")
            with self.assertRaises(ValueError):
                package.engine_assets(root / "data", root / "out")


if __name__ == "__main__":
    unittest.main()
