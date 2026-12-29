#!/usr/bin/env python3
"""Generate built-in Metro360 layout presets, JPEG preview cards, layouts.xml, and default dashhome.xml."""

from __future__ import annotations

import os
import sys

TOOLS_DIR = os.path.dirname(os.path.abspath(__file__))
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

from layout_core import (
    ACTIVE_DASHHOME_PATH,
    LAYOUTS_DIR,
    LAYOUTS_MANIFEST_PATH,
    PREVIEWS_DIR,
    build_dashhome_xml,
    build_layouts_manifest_xml,
    make_disc_slot,
    make_slot,
    save_presets_index,
)
from preview_render import render_layout_preview_jpeg_bytes


def _common_games_slot():
    return make_slot("My Games", "Мои игры", "common://ico_64x_controller.png", "EcNavToURI", "gameslibrary:_RootTitle=%slot_description%;")


def _common_recent_slot():
    return make_slot("Recent", "Недавние", "common://ico_64x_clock.png", "EcNavToURI", "contentlibrary:_SlotCount=10;SortOrder=2;_Launch=true;_Quickplay")


def _common_store_slot():
    return make_slot("Store", "Магазин", "common://ico_64x_Marketplace.png", "EcNavToLocalEpixManifest", "epix://metro360_store.xml")


def _common_apps_slot():
    return make_slot("Apps", "Приложения", "common://ico_64x_Apps.png", "EcNavToURI", "applibrary:_LibraryType=apps;")


def _common_storage_slot():
    return make_slot("Storage", "Хранилище", "common://ico_64x_AllDevices.png", "EcNavToSceneInApp", "Memory.xzp", "DeviceSelector.xur", controller_required=True)


def _common_network_slot():
    return make_slot("Network", "Сеть", "common://ico_64x_network.png", "EcNavToSceneInApp", "Network.xzp", "NetworkMain.xur", controller_required=True)


def _common_system_slot():
    return make_slot("System", "Система", "common://ico_64x_console.png", "EcNavToSettings", controller_required=True)


def _common_layouts_slot():
    return make_slot("Layouts", "Макет дашборда", "common://ico_64x_changeTheme.png", "EcNavToLocalEpixManifest", "epix://metro360_layouts.xml")


def _common_profile_slot():
    return make_slot("Profile", "Профиль", "common://ico_64x_pic.png", "EcShowGamerCard", controller_required=True)


def _common_prefs_slot():
    return make_slot("Preferences", "Предпочтения", "common://ico_64x_SettingsPreferences.png", "EcShowOptionsUI", controller_required=True)


def _common_family_slot():
    return make_slot("Family", "Семейные настройки", "common://ico_64x_family.png", "EcNavToFamilySettings", controller_required=True)


def _common_reboot_slot():
    return make_slot("Reboot", "Перезагрузка", "common://ico_64x_Setting.png", "EcLaunchLocalTitle", "@reboot")


def _common_shutdown_slot():
    return make_slot("Turn Off", "Выключить", "common://ico_64x_TurnOff.png", "EcShutdownConsole")


def _shared_games_channel(template: str = "epix://template6hd.xur") -> dict:
    return {
        "id": "GAMES",
        "description": "игры",
        "template": template,
        "vui_context": "game",
        "slots": [
            _common_games_slot(),
            _common_recent_slot(),
            _common_store_slot(),
            make_disc_slot(),
            make_slot("Installed", "Установленные", "common://ico_64x_installedgame.png", "EcNavToURI", "gameslibrary:_RootTitle=%slot_description%;"),
            _common_storage_slot(),
        ],
    }


def _shared_apps_channel(template: str = "epix://template6hd.xur") -> dict:
    return {
        "id": "APPS",
        "description": "приложения",
        "template": template,
        "vui_context": "",
        "slots": [
            _common_apps_slot(),
            make_slot("DashLaunch", "DashLaunch", "common://ico_64x_Setting.png", "EcLaunchLocalTitle", r"hdd1:\Apps\DashLaunch\DashLaunch\default.xex"),
            make_slot("Omni360", "Omni360", "common://ico_64x_Manage.png", "EcLaunchLocalTitle", r"hdd1:\Utils\Omni360.xex"),
            make_slot("Video", "Видео", "common://ico_64x_video.png", "EcNavToVideoLibrary"),
            make_slot("Music", "Музыка", "common://ico_64x_SongFile.png", "EcNavToMusicLibrary"),
            make_slot("Pictures", "Изображения", "common://ico_64x_pic.png", "EcNavToPictureLibrary"),
        ],
    }


def _shared_settings_channel() -> dict:
    # Always includes "Макет дашборда" so the user can never lose the switcher!
    return {
        "id": "SETTINGS",
        "description": "настройки",
        "template": "epix://template6hd.xur",
        "vui_context": "",
        "slots": [
            _common_system_slot(),
            _common_layouts_slot(),
            _common_storage_slot(),
            _common_network_slot(),
            _common_profile_slot(),
            _common_prefs_slot(),
            _common_reboot_slot(),
            _common_shutdown_slot(),
        ],
    }


PRESETS_DATA = [
    {
        "id": "grid4x2",
        "title": "Сетка 4×2",
        "subtitle": "Ровная сетка из 8 быстрых плиток",
        "model": {
            "id": "nuihub",
            "defaultchannelid": "HOME",
            "channels": [
                {
                    "id": "HOME",
                    "description": "домашняя",
                    "template": "epix://template6hd.xur",
                    "vui_context": "",
                    "slots": [
                        make_disc_slot(),
                        _common_games_slot(),
                        _common_recent_slot(),
                        _common_store_slot(),
                        _common_apps_slot(),
                        _common_storage_slot(),
                        _common_layouts_slot(),
                        _common_reboot_slot(),
                    ],
                },
                _shared_games_channel("epix://template6hd.xur"),
                _shared_apps_channel("epix://template6hd.xur"),
                _shared_settings_channel(),
            ],
        },
    },
    {
        "id": "classic_metro",
        "title": "Классика Metro",
        "subtitle": "Большой центр и 8 плиток вокруг",
        "model": {
            "id": "nuihub",
            "defaultchannelid": "HOME",
            "channels": [
                {
                    "id": "HOME",
                    "description": "домашняя",
                    "template": "epix://Template1HD.xur",
                    "vui_context": "",
                    "slots": [
                        make_disc_slot(),
                        _common_store_slot(),
                        _common_apps_slot(),
                        _common_games_slot(),
                        _common_storage_slot(),
                        _common_recent_slot(),
                        _common_network_slot(),
                        _common_layouts_slot(),
                        _common_system_slot(),
                    ],
                },
                _shared_games_channel("epix://Template4HD.xur"),
                _shared_apps_channel("epix://template6hd.xur"),
                _shared_settings_channel(),
            ],
        },
    },
    {
        "id": "hero_center",
        "title": "Герой по центру",
        "subtitle": "Крупный квадрат в центре + 5 плиток",
        "model": {
            "id": "nuihub",
            "defaultchannelid": "HOME",
            "channels": [
                {
                    "id": "HOME",
                    "description": "домашняя",
                    "template": "epix://Template17HD.xur",
                    "vui_context": "",
                    "slots": [
                        make_disc_slot(),
                        _common_games_slot(),
                        _common_store_slot(),
                        _common_recent_slot(),
                        _common_apps_slot(),
                        _common_layouts_slot(),
                    ],
                },
                _shared_games_channel("epix://Template17HD.xur"),
                _shared_apps_channel("epix://template6hd.xur"),
                _shared_settings_channel(),
            ],
        },
    },
    {
        "id": "minimal_hero",
        "title": "Минимализм",
        "subtitle": "Фокус на играх: 1 большой + 4 плитки",
        "model": {
            "id": "nuihub",
            "defaultchannelid": "HOME",
            "channels": [
                {
                    "id": "HOME",
                    "description": "домашняя",
                    "template": "epix://Template16HD.xur",
                    "vui_context": "",
                    "slots": [
                        _common_games_slot(),
                        make_disc_slot(),
                        _common_recent_slot(),
                        _common_store_slot(),
                        _common_system_slot(),
                    ],
                },
                _shared_games_channel("epix://Template16HD.xur"),
                _shared_apps_channel("epix://Template16HD.xur"),
                _shared_settings_channel(),
            ],
        },
    },
]


def main() -> int:
    os.makedirs(LAYOUTS_DIR, exist_ok=True)
    os.makedirs(PREVIEWS_DIR, exist_ok=True)

    index = []
    for p in PRESETS_DATA:
        pid = p["id"]
        xml_name = f"{pid}.xml"
        jpg_name = f"{pid}.jpg"
        xml_text = build_dashhome_xml(p["model"])
        jpg_bytes = render_layout_preview_jpeg_bytes(
            p["model"],
            title=p["title"],
            subtitle=p["subtitle"],
            size=512,
            quality=92,
        )

        xml_path = os.path.join(LAYOUTS_DIR, xml_name)
        jpg_path = os.path.join(PREVIEWS_DIR, jpg_name)
        with open(xml_path, "w", encoding="utf-8", newline="\n") as f:
            f.write(xml_text)
        with open(jpg_path, "wb") as f:
            f.write(jpg_bytes)

        index.append(
            {
                "id": pid,
                "title": p["title"],
                "subtitle": p["subtitle"],
                "file": xml_name,
                "preview": jpg_name,
                "builtin": True,
            }
        )
        print(f"Generated {xml_name} ({len(xml_text)} B) + {jpg_name} ({len(jpg_bytes)} B)")

    save_presets_index(index)

    # Generate layouts.xml manifest for Settings -> Макет дашборда
    layouts_xml = build_layouts_manifest_xml(index)
    with open(LAYOUTS_MANIFEST_PATH, "w", encoding="utf-8", newline="\n") as f:
        f.write(layouts_xml)
    print(f"Generated layouts.xml ({len(layouts_xml)} B)")

    # Set active default dashhome.xml to grid4x2
    active_xml = build_dashhome_xml(PRESETS_DATA[0]["model"])
    with open(ACTIVE_DASHHOME_PATH, "w", encoding="utf-8", newline="\n") as f:
        f.write(active_xml)
    print(f"Updated dashhome.xml ({len(active_xml)} B)")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
