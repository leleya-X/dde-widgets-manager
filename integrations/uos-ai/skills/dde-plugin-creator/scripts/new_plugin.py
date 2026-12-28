#!/usr/bin/env python3
"""生成一个标准的 DDE 桌面小组件插件骨架。"""
import argparse
import json
import re
import shlex
import sys
from pathlib import Path
from xml.sax.saxutils import escape


QML_TEMPLATE = r'''// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import org.deepin.ds 1.0
import org.deepin.dtk 1.0 as D

Window {
    id: root
    width: @@WIDTH@@
    height: @@HEIGHT@@
    color: "transparent"
    flags: @@FLAGS@@

    readonly property bool isDark: D.DTK.themeType === D.ApplicationHelper.DarkType
    property bool showHint: true
    property bool toggled: false

    property bool hostManaged: false
    property var hostState: ({})
    readonly property string instancePrefix: "dde-plugin-manager-instance="
    readonly property string stateUrl: {
        var args = Qt.application.arguments
        for (var i = 0; i < args.length; ++i) {
            if (args[i].indexOf(instancePrefix) === 0)
                return args[i].substring(instancePrefix.length)
        }
        return ""
    }
    readonly property bool managerManaged: hostManaged || stateUrl.length > 0
    visible: managerManaged
    property real posX: -1
    property real posY: -1
    readonly property bool hasPlacement: posX >= 0 && posY >= 0

    function readPlacement() {
        if (hostManaged)
            return hostState
        if (stateUrl.length === 0)
            return null
        var xhr = new XMLHttpRequest()
        try {
            xhr.open("GET", root.stateUrl, false)
            xhr.send()
            if (xhr.status === 200)
                return JSON.parse(xhr.responseText)
        } catch (e) { }
        return null
    }

    function loadPlacement() {
        var p = readPlacement()
        if (!p)
            return
        var w = root.width
        var h = root.height
        if (typeof p.width === "number" && p.width > 0)
            w = Math.round(p.width)
        if (typeof p.height === "number" && p.height > 0)
            h = Math.round(p.height)
        if (w !== root.width)
            root.width = w
        if (h !== root.height)
            root.height = h
        if (typeof p.x === "number" && typeof p.y === "number") {
            var nx = Math.max(0, Math.round(p.x - w / 2))
            var ny = Math.max(0, Math.round(p.y - h / 2))
            if (nx !== posX) posX = nx
            if (ny !== posY) posY = ny
        }
@@CONFIG_CODE@@
    }

    Timer {
        interval: 30
        running: root.managerManaged
        repeat: true
        onTriggered: root.loadPlacement()
    }

    Component.onCompleted: {
        if (root.managerManaged)
            loadPlacement()
    }

    D.DWindow.enabled: true
    D.DWindow.windowRadius: 18
    D.DWindow.enableBlurWindow: true
    D.DWindow.shadowOffset: Qt.point(0, 6)
    D.DWindow.shadowColor: Qt.rgba(0, 0, 0, root.isDark ? 0.30 : 0.12)
    D.DWindow.borderColor: Qt.rgba(0, 0, 0, root.isDark ? 0.7 : 0.1)
    palette: D.DTK.palette

    DLayerShellWindow.anchors: hasPlacement
        ? (DLayerShellWindow.AnchorTop | DLayerShellWindow.AnchorLeft)
        : (DLayerShellWindow.AnchorBottom | DLayerShellWindow.AnchorLeft)
    DLayerShellWindow.layer: DLayerShellWindow.@@LAYER@@
    DLayerShellWindow.topMargin: hasPlacement ? posY : 0
    DLayerShellWindow.bottomMargin: hasPlacement ? 0 : 96
    DLayerShellWindow.leftMargin: hasPlacement ? posX : 40
    DLayerShellWindow.keyboardInteractivity:
        DLayerShellWindow.KeyboardInteractivityNone

    D.StyledBehindWindowBlur {
        control: parent
        anchors.fill: parent
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 10

        D.Label {
            text: @@NAME_LITERAL@@
            font: D.DTK.fontManager.t4
            color: D.DTK.palette.windowText
            Layout.fillWidth: true
        }

        D.Label {
            visible: root.showHint
            text: @@HINT_LITERAL@@
            font: D.DTK.fontManager.t9
            color: D.DTK.palette.windowText
            opacity: 0.65
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        Item {
            Layout.fillHeight: true
        }

@@INTERACTIVE_CODE@@
    }
}
'''

INTERACTIVE_BUTTON = r'''        D.Button {
            text: root.toggled ? "已点击" : "点击"
            Layout.alignment: Qt.AlignHCenter
            onClicked: root.toggled = !root.toggled
        }
'''


def fail(message: str) -> None:
    print(f"error: {message}", file=sys.stderr)
    raise SystemExit(1)


def group_key(plugin_id: str) -> str:
    tail = plugin_id.rsplit(".", 1)[-1]
    key = re.sub(r"[^A-Za-z0-9_]", "_", tail)
    if not key or not key[0].isalpha():
        key = "widget_" + key
    return key


def make_preview_svg(name: str, plugin_id: str) -> str:
    title = escape(name)
    ident = escape(plugin_id)
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="600" height="360" viewBox="0 0 600 360">
  <defs>
    <linearGradient id="bg" x1="0" y1="0" x2="1" y2="1">
      <stop offset="0" stop-color="#0c1624"/>
      <stop offset="0.58" stop-color="#1d4c6b"/>
      <stop offset="1" stop-color="#dbe9f6"/>
    </linearGradient>
    <linearGradient id="card" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#26384c"/>
      <stop offset="1" stop-color="#182433"/>
    </linearGradient>
  </defs>
  <rect width="600" height="360" fill="url(#bg)"/>
  <circle cx="92" cy="76" r="150" fill="#3b82f6" opacity="0.12"/>
  <circle cx="520" cy="300" r="170" fill="#ffffff" opacity="0.32"/>
  <rect x="70" y="52" width="460" height="256" rx="26" fill="url(#card)" stroke="#ffffff" stroke-opacity="0.18"/>
  <text x="108" y="128" font-family="Noto Sans CJK SC, sans-serif" font-size="34" font-weight="600" fill="#f1f7ff">{title}</text>
  <text x="108" y="176" font-family="Noto Sans CJK SC, sans-serif" font-size="17" fill="#b8c9db">DDE 桌面小组件</text>
  <rect x="108" y="202" width="54" height="5" rx="2.5" fill="#58a6ff"/>
  <text x="108" y="250" font-family="Noto Sans CJK SC, sans-serif" font-size="13" fill="#92a6ba">{ident}</text>
</svg>
'''


def make_settings(name: str, group: str) -> dict:
    return {
        "groups": [
            {
                "key": group,
                "name": name,
                "groups": [
                    {
                        "key": "general",
                        "name": "通用",
                        "options": [
                            {
                                "key": "showHint",
                                "name": "显示提示",
                                "type": "switchbutton",
                                "default": True,
                            }
                        ],
                    }
                ],
            }
        ]
    }


def render_qml(args, interactive: bool, settings: bool) -> str:
    if interactive:
        flags = "Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus"
        layer = "LayerButtom"
        interactive_code = INTERACTIVE_BUTTON
    else:
        flags = ("Qt.FramelessWindowHint | Qt.WindowTransparentForInput | "
                 "Qt.WindowDoesNotAcceptFocus")
        layer = "LayerBackground"
        interactive_code = ""

    config_code = ""
    if settings:
        key = group_key(args.id)
        config_code = (
            "        var cfg = p.config || {}\n"
            f"        var settings = cfg.{key} || {{}}\n"
            "        var general = settings.general || {}\n"
            "        if (typeof general.showHint === \"boolean\")\n"
            "            root.showHint = general.showHint"
        )
    else:
        config_code = "        // 可在 p.config 中读取实例配置"

    hint = "在 main.qml 中实现小组件内容；按需添加交互和设置项。"
    qml = QML_TEMPLATE
    replacements = {
        "@@WIDTH@@": str(args.width),
        "@@HEIGHT@@": str(args.height),
        "@@FLAGS@@": flags,
        "@@LAYER@@": layer,
        "@@NAME_LITERAL@@": json.dumps(args.name, ensure_ascii=False),
        "@@HINT_LITERAL@@": json.dumps(hint, ensure_ascii=False),
        "@@CONFIG_CODE@@": config_code,
        "@@INTERACTIVE_CODE@@": interactive_code,
    }
    for token, value in replacements.items():
        qml = qml.replace(token, value)
    return qml


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="创建 DDE 桌面小组件插件骨架")
    parser.add_argument("--id", required=True, help="插件 Id，例如 org.example.weather")
    parser.add_argument("--name", required=True, help="显示名称")
    parser.add_argument("--description", default="", help="可选描述")
    parser.add_argument("--version", default="1.0", help="插件版本，默认 1.0")
    parser.add_argument("--out", default=".", help="输出目录，默认当前目录")
    parser.add_argument("--width", type=int, default=320)
    parser.add_argument("--height", type=int, default=160)
    parser.add_argument("--min-width", type=int)
    parser.add_argument("--min-height", type=int)
    parser.add_argument("--interactive", action="store_true", help="生成可接收鼠标点击的插件")
    parser.add_argument("--settings", action="store_true", help="生成设置页")
    parser.add_argument("--no-preview", action="store_true", help="不生成 preview.svg")
    parser.add_argument("--force", action="store_true", help="覆盖已存在的插件目录")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_.-]*", args.id):
        fail("插件 Id 只能由字母、数字、点、短横线和下划线组成，且以字母开头")
    if args.id.startswith(("org.deepin.ds.", "org.deepin.dde.")):
        fail("插件 Id 不能以 org.deepin.ds. 或 org.deepin.dde. 开头")
    if not args.name.strip():
        fail("插件名称不能为空")
    if args.width <= 0 or args.height <= 0:
        fail("Width/Height 必须为正数")
    if args.min_width is not None and args.min_width > args.width:
        fail("MinWidth 不能大于 Width")
    if args.min_height is not None and args.min_height > args.height:
        fail("MinHeight 不能大于 Height")

    out_dir = Path(args.out).expanduser().resolve()
    plugin_dir = out_dir / args.id
    if plugin_dir.exists() and not args.force:
        fail(f"{plugin_dir} 已存在；如需覆盖请加 --force")
    if plugin_dir.exists():
        import shutil
        shutil.rmtree(plugin_dir)
    plugin_dir.mkdir(parents=True)

    plugin = {
        "Version": args.version,
        "Id": args.id,
        "Url": "main.qml",
        "ContainmentType": "Panel",
        "Category": "DesktopWidget",
        "Visibility": "Public",
        "Name": args.name,
        "Description": args.description or args.name,
        "Width": args.width,
        "Height": args.height,
    }
    if args.min_width is not None:
        plugin["MinWidth"] = args.min_width
    if args.min_height is not None:
        plugin["MinHeight"] = args.min_height

    if not args.no_preview:
        plugin["Preview"] = "preview.svg"
        (plugin_dir / "preview.svg").write_text(
            make_preview_svg(args.name, args.id), encoding="utf-8")

    if args.settings:
        (plugin_dir / "settings.json").write_text(
            json.dumps(make_settings(args.name, group_key(args.id)),
                       ensure_ascii=False, indent=2) + "\n",
            encoding="utf-8")

    (plugin_dir / "metadata.json").write_text(
        json.dumps({"Plugin": plugin}, ensure_ascii=False, indent=2) + "\n",
        encoding="utf-8")
    (plugin_dir / "main.qml").write_text(
        render_qml(args, args.interactive, args.settings), encoding="utf-8")

    for path in plugin_dir.iterdir():
        if path.is_file():
            path.chmod(0o644)

    validator = Path(__file__).with_name("validate_plugin.py")
    print(f"created: {plugin_dir}")
    print(f"mode: {'interactive' if args.interactive else 'click-through'}")
    print(f"settings: {'yes' if args.settings else 'no'}")
    print(f"preview: {'no' if args.no_preview else 'preview.svg'}")
    print("next:")
    print(f"  python3 {shlex.quote(str(validator))} {shlex.quote(str(plugin_dir))}")
    print(f"  tar -czf {shlex.quote(args.id + '-' + args.version + '.tar.gz')} "
          f"-C {shlex.quote(str(plugin_dir.parent))} {shlex.quote(args.id)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
