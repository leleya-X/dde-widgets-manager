#!/usr/bin/env python3
"""扫描 dde-shell 插件包并生成 applets.json 清单。

用法:
    scan_applets.py [--output PATH]

扫描顺序（与 dde-shell 的 DPluginLoader 包搜索顺序一致）:
    DDE_SHELL_PACKAGE_PATH（冒号分隔）
    ~/.local/share/dde-shell
    /usr/local/share/dde-shell
    /usr/share/dde-shell
    /var/lib/linglong/entries/apps/share/dde-shell
    /var/lib/linglong/entries/share/dde-shell
同 Id 的插件以先出现者为准（用户目录可覆盖系统目录）。
"""
import argparse
import json
import os
import sys
from pathlib import Path

DEFAULT_OUTPUT = Path(__file__).resolve().parent.parent / "org.example.pluginmanager" / "applets.json"

SYSTEM_DIRS = [
    "~/.local/share/dde-shell",
    "/usr/local/share/dde-shell",
    "/usr/share/dde-shell",
    "/var/lib/linglong/entries/apps/share/dde-shell",
    "/var/lib/linglong/entries/share/dde-shell",
]


def search_dirs():
    dirs = []
    env = os.environ.get("DDE_SHELL_PACKAGE_PATH", "")
    for item in env.split(":"):
        if item.strip():
            dirs.append(Path(item.strip()).expanduser())
    for item in SYSTEM_DIRS:
        dirs.append(Path(item).expanduser())
    result, seen = [], set()
    for d in dirs:
        key = str(d)
        if key not in seen and d.is_dir():
            seen.add(key)
            result.append(d)
    return result


def source_of(root: Path) -> str:
    home = Path.home()
    try:
        root.relative_to(home)
        return "user"
    except ValueError:
        return "system"


def scan():
    applets = {}
    for root in search_dirs():
        for sub in sorted(root.iterdir()):
            meta_file = sub / "metadata.json"
            if not sub.is_dir() or not meta_file.is_file():
                continue
            try:
                plugin = json.loads(meta_file.read_text(encoding="utf-8")).get("Plugin", {})
            except (OSError, ValueError) as exc:
                print(f"skip {meta_file}: {exc}", file=sys.stderr)
                continue
            pid = plugin.get("Id", "")
            if not pid or pid in applets:
                continue
            is_root = plugin.get("ContainmentType") == "Panel" and not plugin.get("Parent")
            applets[pid] = {
                "pluginId": pid,
                "version": str(plugin.get("Version", "")),
                "url": plugin.get("Url", ""),
                "parent": plugin.get("Parent", ""),
                "containmentType": plugin.get("ContainmentType", ""),
                "category": plugin.get("Category", ""),
                "visibility": plugin.get("Visibility", ""),
                "isRoot": is_root,
                "source": source_of(root),
                "path": str(sub),
            }
    return sorted(applets.values(), key=lambda a: (not a["isRoot"], a["pluginId"]))


def main():
    parser = argparse.ArgumentParser(description="扫描 dde-shell applet 生成清单")
    parser.add_argument("--output", default=str(DEFAULT_OUTPUT))
    args = parser.parse_args()

    items = scan()
    out = Path(args.output)
    out.parent.mkdir(parents=True, exist_ok=True)
    payload = {"schema": 1, "count": len(items), "applets": items}
    out.write_text(json.dumps(payload, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    roots = sum(1 for a in items if a["isRoot"])
    print(f"scanned {len(items)} applets ({roots} root panels) -> {out}")


if __name__ == "__main__":
    main()
