#!/usr/bin/env python3
"""MotoGP 24 Addon Framework command-line tools.

    python tools/maf.py validate addons/          # check every addon.json
    python tools/maf.py new my-addon              # create an addon from the template
    python tools/maf.py package addons/my-addon   # zip an addon into dist/
    python tools/maf.py install addons/my-addon --game "C:/.../MotoGP24"

The C++ runtime runs the same checks at load time; this tool lets authors and
CI catch mistakes without starting the game.
"""
from __future__ import annotations

import argparse
import json
import re
import shutil
import sys
import zipfile
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
SCHEMA = REPO / "sdk" / "schema" / "addon.schema.json"
API_VERSION = 1
ADDON_ID = re.compile(r"^[a-z0-9][a-z0-9-]{1,63}$")

# VERIFY: default UE4SS install location for MotoGP 24.
UE4SS_MODS_SUBDIR = Path("MotoGP24") / "Binaries" / "Win64" / "ue4ss" / "Mods"


def semantic_errors(manifest: dict, addon_dir: Path | None) -> list[str]:
    """Checks JSON Schema can't express (mirrors core/src/manifest.cpp)."""
    errors: list[str] = []
    seen: set[str] = set()
    for p in manifest.get("parameters", []) or []:
        if not isinstance(p, dict):
            continue
        pid = p.get("id", "?")
        if pid in seen:
            errors.append(f"duplicate parameter id '{pid}'")
        seen.add(pid)
        lo, hi, d = p.get("min"), p.get("max"), p.get("default")
        if isinstance(lo, (int, float)) and isinstance(hi, (int, float)) and lo > hi:
            errors.append(f"parameter '{pid}': min must be <= max")
        if p.get("type") in ("int", "float") and isinstance(d, (int, float)) and not isinstance(d, bool):
            if (isinstance(lo, (int, float)) and d < lo) or (isinstance(hi, (int, float)) and d > hi):
                errors.append(f"parameter '{pid}': default is outside [min, max]")
        if p.get("type") == "enum" and isinstance(p.get("options"), list) and d not in p["options"]:
            errors.append(f"parameter '{pid}': default '{d}' is not in options")
    if addon_dir is not None:
        entry = manifest.get("entry", "scripts/main.lua")
        if isinstance(entry, str) and ".." not in entry and not (addon_dir / entry).is_file():
            errors.append(f"entry file '{entry}' not found")
        if isinstance(manifest.get("id"), str) and manifest["id"] != addon_dir.name:
            errors.append(f"folder name '{addon_dir.name}' should match id '{manifest['id']}'")
    return errors


def validate_addon(addon_dir: Path) -> list[str]:
    manifest_path = addon_dir / "addon.json"
    try:
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    except FileNotFoundError:
        return ["addon.json not found"]
    except json.JSONDecodeError as e:
        return [f"addon.json is not valid JSON: {e}"]

    errors: list[str] = []
    try:
        import jsonschema  # type: ignore
    except ImportError:
        jsonschema = None
    if jsonschema is not None:
        schema = json.loads(SCHEMA.read_text(encoding="utf-8"))
        validator = jsonschema.Draft202012Validator(schema)
        for err in sorted(validator.iter_errors(manifest), key=lambda e: list(e.path)):
            where = "/".join(str(x) for x in err.path) or "(root)"
            errors.append(f"{where}: {err.message}")
    else:
        print("note: pip install jsonschema for full schema checks", file=sys.stderr)
    return errors + semantic_errors(manifest, addon_dir)


def find_addons(path: Path) -> list[Path]:
    if (path / "addon.json").is_file():
        return [path]
    return sorted(p for p in path.iterdir() if (p / "addon.json").is_file())


def cmd_validate(args: argparse.Namespace) -> int:
    addons = [a for p in args.paths for a in find_addons(Path(p))]
    if not addons:
        print("no addons found", file=sys.stderr)
        return 1
    failed = 0
    for a in addons:
        errs = validate_addon(a)
        print(f"{'FAIL' if errs else 'ok  '} {a}")
        for e in errs:
            print(f"     - {e}")
        failed += bool(errs)
    print(f"{len(addons)} addon(s), {failed} failed")
    return 1 if failed else 0


def cmd_new(args: argparse.Namespace) -> int:
    if not ADDON_ID.match(args.id):
        print("id must be lowercase letters, digits and dashes", file=sys.stderr)
        return 1
    dest = Path(args.dir) / args.id
    if dest.exists():
        print(f"{dest} already exists", file=sys.stderr)
        return 1
    (dest / "scripts").mkdir(parents=True)
    manifest = {
        "$schema": "../../sdk/schema/addon.schema.json",
        "id": args.id,
        "name": args.name or args.id.replace("-", " ").title(),
        "version": "0.1.0",
        "author": "",
        "description": "",
        "game": "motogp24",
        "api_version": API_VERSION,
        "entry": "scripts/main.lua",
        "parameters": [{"id": "enabled", "label": "Enabled", "type": "bool", "default": True}],
    }
    (dest / "addon.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    (dest / "scripts" / "main.lua").write_text(
        "-- See sdk/lua/addon_api.lua for the Addon API.\n\n"
        "Addon.on_change(\"enabled\", function(value)\n"
        "    Addon.log(value and \"enabled\" or \"disabled\")\n"
        "end)\n\n"
        "Addon.log(\"loaded\")\n",
        encoding="utf-8",
    )
    print(f"created {dest}")
    return 0


def cmd_package(args: argparse.Namespace) -> int:
    addon = Path(args.addon)
    errs = validate_addon(addon)
    if errs:
        print("refusing to package an invalid addon:", *errs, sep="\n  - ", file=sys.stderr)
        return 1
    manifest = json.loads((addon / "addon.json").read_text(encoding="utf-8"))
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    zip_path = out / f"{manifest['id']}-{manifest['version']}.zip"
    with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED) as z:
        for f in sorted(addon.rglob("*")):
            if f.is_file() and not f.name.startswith("."):
                z.write(f, Path(manifest["id"]) / f.relative_to(addon))
    print(f"wrote {zip_path}")
    return 0


def cmd_install(args: argparse.Namespace) -> int:
    addon = Path(args.addon)
    errs = validate_addon(addon)
    if errs:
        print("refusing to install an invalid addon:", *errs, sep="\n  - ", file=sys.stderr)
        return 1
    mods = Path(args.game) / UE4SS_MODS_SUBDIR
    if not mods.is_dir():
        print(f"UE4SS Mods folder not found at {mods}; install UE4SS first (docs/getting-started.md)",
              file=sys.stderr)
        return 1
    dest = mods / "AddonFramework" / "addons" / addon.name
    if dest.exists():
        shutil.rmtree(dest)
    shutil.copytree(addon, dest)
    print(f"installed to {dest}")
    return 0


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(prog="maf", description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest="cmd", required=True)

    v = sub.add_parser("validate", help="validate addon manifests")
    v.add_argument("paths", nargs="+")
    v.set_defaults(fn=cmd_validate)

    n = sub.add_parser("new", help="create a new addon from the template")
    n.add_argument("id")
    n.add_argument("--name")
    n.add_argument("--dir", default=str(REPO / "addons"))
    n.set_defaults(fn=cmd_new)

    p = sub.add_parser("package", help="zip an addon for sharing")
    p.add_argument("addon")
    p.add_argument("--out", default=str(REPO / "dist"))
    p.set_defaults(fn=cmd_package)

    i = sub.add_parser("install", help="copy an addon into your game's UE4SS folder")
    i.add_argument("addon")
    i.add_argument("--game", required=True, help="MotoGP 24 install folder")
    i.set_defaults(fn=cmd_install)

    args = ap.parse_args(argv)
    return args.fn(args)


if __name__ == "__main__":
    sys.exit(main())
