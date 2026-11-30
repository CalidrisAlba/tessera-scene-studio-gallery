#!/usr/bin/env python3
"""Copies the preset pictures of Scene Studio's saved scenes to Home Assistant's /local/ folder.

Tessera screens may only show pictures of Home Assistant's own: /local/, /api/image/serve/ and
/api/image_proxy/. Scene Studio serves its pictures under /api/scene_studio/image/..., which a
screen refuses, so the Scene gallery tile asks for them under /local/<folder>/<scene>.jpeg instead.
This script puts them there: it reads Scene Studio's files (no Home Assistant running needed, and
nothing of Scene Studio is changed), finds each saved scene's entity id in Home Assistant's entity
registry and each scene's preset picture, and copies that picture to

    <config>/www/<folder>/<object id>.jpeg          (object id = the part of scene.xxx after "scene.")

so the tile finds it at /local/<folder>/<object id>.jpeg. Run it again whenever scenes or their
pictures change (a cron job or an automation with shell_command works well). Idempotent: pictures
that are already there, unchanged, are left alone; with --prune it also removes files in the
folder that no scene wants any more.

Usage, from Home Assistant's config directory (or pass it):
    python3 scripts/sync_scene_images.py [--config /path/to/config] [--folder scene-gallery]
                                        [--prune] [--dry-run] [--quiet]

The whole script is the Python standard library; it runs under python3 on the Home Assistant host,
in an SSH session or an add-on shell.
"""

from __future__ import annotations

import argparse
import json
import shutil
import sys
from pathlib import Path

JPEG_MAGIC = b"\xff\xd8\xff"


def read_json(path: Path):
    """A JSON file read, or None when there is none or it cannot be read (with a note)."""
    if not path.is_file():
        return None
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (json.JSONDecodeError, OSError) as err:
        print(f"warning: cannot read {path}: {err}", file=sys.stderr)
        return None


def entity_ids_of_saved_scenes(config: Path) -> dict[str, str]:
    """Saved scene id -> entity id, from Home Assistant's entity registry.

    Each of Scene Studio's saved scenes is a scene entity whose unique id is "saved_scene_<id>".
    """
    registry = read_json(config / ".storage" / "core.entity_registry") or {}
    entities = (registry.get("data") or {}).get("entities") or []
    out: dict[str, str] = {}
    for entity in entities:
        unique_id = entity.get("unique_id") or ""
        entity_id = entity.get("entity_id") or ""
        if unique_id.startswith("saved_scene_") and entity_id.startswith("scene."):
            out[unique_id[len("saved_scene_"):]] = entity_id
    return out


def saved_scenes(config: Path) -> list[dict]:
    """The saved scenes, from Scene Studio's storage (Home Assistant wraps it in "data")."""
    storage = read_json(config / ".storage" / "scene_studio.saved_scenes") or {}
    data = storage.get("data") if isinstance(storage.get("data"), dict) else storage
    scenes = data.get("scenes") or []
    return scenes if isinstance(scenes, list) else []


def preset_images(integration: Path) -> tuple[dict[str, str], dict[str, str]]:
    """Preset id -> image file value, built-in first, custom and overrides on top.

    A built-in preset's image lies in the integration's assets folder; a preset made in the panel
    or a replaced image of a built-in preset lies in its userdata folder (under "user/" when the
    panel stored it). This returns the value as stored ("img"), not the path; resolve_image() finds
    the file.
    """
    builtin = read_json(integration / "presets.json") or {}
    images = {p.get("id"): p.get("img") for p in builtin.get("presets") or [] if p.get("id")}
    custom = read_json(integration / "userdata" / "custom" / "presets.json") or {}
    for preset in custom.get("presets") or []:
        if preset.get("id"):
            images[preset["id"]] = preset.get("img")
    overrides = custom.get("overrides") or {}
    for preset_id, override in overrides.items():
        if isinstance(override, dict) and override.get("img"):
            images[preset_id] = override["img"]
    return images


def resolve_image(integration: Path, img: str) -> Path | None:
    """The file of an image value: the panel's user images, then the userdata assets, then the
    integration's own (Scene Studio looks in the same order, images.py)."""
    userdata = integration / "userdata" / "custom"
    candidates = []
    if img.startswith("user/"):
        candidates.append(userdata / "assets" / "user" / img[len("user/"):])
    else:
        candidates.append(userdata / "assets" / img)
        candidates.append(integration / "assets" / img)
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    return None


def is_jpeg(path: Path) -> bool:
    try:
        return path.open("rb").read(3) == JPEG_MAGIC
    except OSError:
        return False


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(
        description="Copy Scene Studio's preset pictures to /local/, for the Scene gallery tile."
    )
    parser.add_argument("--config", default=".", help="Home Assistant's config directory (default: .)")
    parser.add_argument("--folder", default="scene-gallery",
                        help="the tile's Picture folder option (default: scene-gallery)")
    parser.add_argument("--prune", action="store_true",
                        help="also remove files in the folder that no scene wants any more")
    parser.add_argument("--dry-run", action="store_true", help="say what would happen, change nothing")
    parser.add_argument("--quiet", action="store_true", help="only warnings")
    args = parser.parse_args(argv)

    config = Path(args.config).resolve()
    integration = config / "custom_components" / "scene_studio"
    target_dir = config / "www" / args.folder

    missing = [p for p in (config / ".storage", integration / "presets.json") if not p.exists()]
    if missing:
        print(f"error: not Home Assistant's config directory, or Scene Studio is not installed: "
              f"missing {', '.join(str(p) for p in missing)}", file=sys.stderr)
        return 1

    entities = entity_ids_of_saved_scenes(config)
    images = preset_images(integration)

    copied, unchanged, broken = 0, 0, 0
    wanted: set[str] = set()
    for scene in saved_scenes(config):
        scene_id = scene.get("id") or ""
        name = scene.get("name") or scene_id
        entity_id = entities.get(scene_id)
        if not entity_id:
            print(f"warning: no scene entity for {name!r} (not registered?); skipped", file=sys.stderr)
            broken += 1
            continue
        img = images.get(scene.get("preset_id") or "")
        if not img:
            print(f"warning: no preset picture for {name!r}"
                  + (" (a music or daytime scene)" if not scene.get("preset_id") else "")
                  + "; the tile shows its name without a picture", file=sys.stderr)
            broken += 1
            continue
        source = resolve_image(integration, img)
        if source is None:
            print(f"warning: picture of {name!r} not found: {img}", file=sys.stderr)
            broken += 1
            continue

        target = target_dir / f"{entity_id[len('scene.'):]}.jpeg"
        wanted.add(target.name)
        if target.is_file() and target.read_bytes() == source.read_bytes():
            unchanged += 1
            continue
        if not args.dry_run:
            target_dir.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, target)
        if not is_jpeg(source):
            print(f"warning: picture of {name!r} is not a JPEG ({source.name}); Tessera screens "
                  f"with a JPEG decoder (S3, P4) will not show it until it is converted", file=sys.stderr)
        copied += 1

    pruned: list[str] = []
    if args.prune and target_dir.is_dir():
        for file in sorted(target_dir.iterdir()):
            if file.is_file() and file.name not in wanted:
                pruned.append(file.name)
                if not args.dry_run:
                    file.unlink()

    if not args.quiet:
        print(f"{copied} picture{'s' if copied != 1 else ''} copied, {unchanged} already there, "
              f"{broken} without a picture" + (f", {len(pruned)} removed" if pruned else "")
              + (" (nothing written: --dry-run)" if args.dry_run else ""))
        print(f"the tile finds them at /local/{args.folder}/<scene>.jpeg "
              f"(the tile's Picture folder option must say: {args.folder})")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
