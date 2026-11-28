import json
import sys
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import maf  # noqa: E402

REPO = Path(__file__).resolve().parent.parent


def write_addon(root: Path, manifest: dict, entry: bool = True) -> Path:
    d = root / manifest.get("id", "x")
    (d / "scripts").mkdir(parents=True)
    (d / "addon.json").write_text(json.dumps(manifest))
    if entry:
        (d / "scripts" / "main.lua").write_text("-- ok")
    return d


BASE = {"id": "demo", "name": "Demo", "version": "1.0.0", "game": "motogp24"}


def test_example_addon_is_valid():
    assert maf.validate_addon(REPO / "addons" / "example-tyre-grip") == []


def test_schema_and_semantic_errors(tmp_path):
    d = write_addon(tmp_path, {**BASE, "game": "motogp23", "parameters": [
        {"id": "g", "type": "float", "default": 9, "min": 0, "max": 1},
        {"id": "m", "type": "enum", "options": ["a"], "default": "z"},
        {"id": "g", "type": "bool", "default": "yes"},
    ]})
    errs = "\n".join(maf.validate_addon(d))
    assert "motogp24" in errs
    assert "outside [min, max]" in errs
    assert "not in options" in errs
    assert "duplicate parameter id" in errs
    assert "boolean" in errs


def test_missing_entry_and_folder_mismatch(tmp_path):
    d = write_addon(tmp_path, BASE, entry=False)
    d = d.rename(tmp_path / "other-name")
    errs = "\n".join(maf.validate_addon(d))
    assert "entry file" in errs
    assert "should match id" in errs


def test_new_then_package(tmp_path):
    assert maf.main(["new", "my-addon", "--dir", str(tmp_path)]) == 0
    addon = tmp_path / "my-addon"
    assert maf.validate_addon(addon) == []
    assert maf.main(["package", str(addon), "--out", str(tmp_path / "dist")]) == 0
    with zipfile.ZipFile(tmp_path / "dist" / "my-addon-0.1.0.zip") as z:
        assert sorted(z.namelist()) == ["my-addon/addon.json", "my-addon/scripts/main.lua"]


def test_new_rejects_bad_id(tmp_path):
    assert maf.main(["new", "Bad Id", "--dir", str(tmp_path)]) == 1


def test_package_refuses_invalid(tmp_path):
    d = write_addon(tmp_path, {**BASE, "version": "one"})
    assert maf.main(["package", str(d), "--out", str(tmp_path / "dist")]) == 1


def test_validate_command_exit_codes(tmp_path):
    assert maf.main(["validate", str(REPO / "addons")]) == 0
    write_addon(tmp_path, {**BASE, "id": "bad"}, entry=False)
    assert maf.main(["validate", str(tmp_path)]) == 1
