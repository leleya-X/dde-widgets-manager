#!/usr/bin/env python3
"""校验 dde-plugin-manager 桌面小组件插件目录。"""
import argparse
import json
import re
import sys
from pathlib import Path


REQUIRED_KEYS = ("Version", "Id", "Url", "ContainmentType", "Category", "Name")


def positive_int(value) -> bool:
    return isinstance(value, int) and not isinstance(value, bool) and value > 0


def validate(pkg_dir: Path) -> list[str]:
    errors: list[str] = []
    warnings: list[str] = []

    metadata_file = pkg_dir / "metadata.json"
    if not metadata_file.is_file():
        return [f"missing {metadata_file}"]
    try:
        metadata = json.loads(metadata_file.read_text(encoding="utf-8"))
    except (OSError, ValueError) as exc:
        return [f"invalid metadata.json: {exc}"]
    plugin = metadata.get("Plugin") if isinstance(metadata, dict) else None
    if not isinstance(plugin, dict):
        return ["metadata.json must contain a Plugin object"]

    for key in REQUIRED_KEYS:
        if not plugin.get(key):
            errors.append(f"Plugin missing '{key}'")

    plugin_id = plugin.get("Id")
    if plugin_id and plugin_id != pkg_dir.name:
        errors.append(f"Plugin.Id '{plugin_id}' != directory name '{pkg_dir.name}'")
    if isinstance(plugin_id, str) and plugin_id.startswith(
            ("org.deepin.ds.", "org.deepin.dde.")):
        errors.append("Plugin.Id must not use the system prefix org.deepin.ds/dde")
    if isinstance(plugin_id, str) and not re.fullmatch(
            r"[A-Za-z][A-Za-z0-9_.-]*", plugin_id):
        errors.append("Plugin.Id has an unsupported character")

    category = plugin.get("Category")
    if category and category != "DesktopWidget":
        errors.append("Plugin.Category must be DesktopWidget")

    url = plugin.get("Url")
    url_file = None
    if isinstance(url, str) and url:
        url_file = pkg_dir / url
        if not url_file.is_file():
            errors.append(f"Url file not found: {url}")
            url_file = None

    for key in ("Width", "Height", "MinWidth", "MinHeight"):
        value = plugin.get(key)
        if value is not None and not positive_int(value):
            errors.append(f"Plugin.{key} must be a positive integer")
    for default_key, min_key in (("Width", "MinWidth"), ("Height", "MinHeight")):
        default = plugin.get(default_key)
        minimum = plugin.get(min_key)
        if positive_int(default) and positive_int(minimum) and minimum > default:
            errors.append(f"Plugin.{min_key} must not exceed {default_key}")

    preview = plugin.get("Preview")
    if preview is not None:
        if not isinstance(preview, str) or not preview:
            errors.append("Plugin.Preview must be a non-empty path")
        elif not (pkg_dir / preview).is_file():
            errors.append(f"Preview file not found: {preview}")
    else:
        found = [name for name in
                 ("preview.png", "preview.jpg", "preview.jpeg",
                  "preview.webp", "preview.svg")
                 if (pkg_dir / name).is_file()]
        if not found:
            warnings.append("no preview image found; manager will show a placeholder")

    if url_file and url_file.suffix.lower() == ".qml":
        text = url_file.read_text(encoding="utf-8", errors="ignore")
        if "org.deepin.ds" not in text:
            errors.append(f"{url_file.name}: missing 'import org.deepin.ds 1.0'")
        if "hostManaged" not in text or "hostState" not in text:
            errors.append(f"{url_file.name}: missing hostManaged/hostState injection protocol")

    settings_file = pkg_dir / "settings.json"
    if settings_file.is_file():
        try:
            groups = json.loads(settings_file.read_text(encoding="utf-8")).get("groups")
        except (OSError, ValueError) as exc:
            errors.append(f"invalid settings.json: {exc}")
        else:
            if not isinstance(groups, list) or not groups:
                errors.append("settings.json must contain a non-empty 'groups' array")

    if (pkg_dir / "applets.json").exists():
        errors.append("unexpected generated applets.json in plugin package")

    for message in warnings:
        print(f"WARNING: {message}", file=sys.stderr)
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description="校验 DDE 桌面小组件插件目录")
    parser.add_argument("plugin_dir", type=Path)
    args = parser.parse_args()

    errors = validate(args.plugin_dir)
    if errors:
        for error in errors:
            print(f"INVALID: {error}", file=sys.stderr)
        return 1
    print(f"valid plugin package: {args.plugin_dir}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
