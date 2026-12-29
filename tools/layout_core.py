#!/usr/bin/env python3
"""Shared layout model, exact dash.xex XUR8 template catalog, XML codec, and presets store."""

from __future__ import annotations

import json
import os
import re
import xml.etree.ElementTree as ET
from xml.sax.saxutils import escape as xml_escape

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
ASSETS_DIR = os.path.join(REPO_ROOT, "plugin", "assets")
LAYOUTS_DIR = os.path.join(ASSETS_DIR, "layouts")
PREVIEWS_DIR = os.path.join(ASSETS_DIR, "previews")
PRESETS_INDEX_PATH = os.path.join(LAYOUTS_DIR, "presets.json")
ACTIVE_DASHHOME_PATH = os.path.join(ASSETS_DIR, "dashhome.xml")
LAYOUTS_MANIFEST_PATH = os.path.join(ASSETS_DIR, "layouts.xml")

# Exact pixel-verified geometry extracted from dash.xex 2.0.17559.0 XUR8 headers.
# Slot order matches the exact slot indices ("1", "2", ...) inside each XUR8 template.
TEMPLATES: list[dict] = [
    {
        "uri": "epix://template6hd.xur",
        "key": "template6hd",
        "name": "Сетка 4×2",
        "short": "4×2",
        "description": "Ровная сетка из 8 квадратных плиток — идеально для быстрого доступа",
        "container_w": 800,
        "container_h": 398,
        "slots": [
            {"index": 1, "x": 0,   "y": 0,   "w": 197, "h": 197, "hero": False},
            {"index": 2, "x": 201, "y": 0,   "w": 197, "h": 197, "hero": False},
            {"index": 3, "x": 402, "y": 0,   "w": 197, "h": 197, "hero": False},
            {"index": 4, "x": 603, "y": 0,   "w": 197, "h": 197, "hero": False},
            {"index": 5, "x": 0,   "y": 201, "w": 197, "h": 197, "hero": False},
            {"index": 6, "x": 201, "y": 201, "w": 197, "h": 197, "hero": False},
            {"index": 7, "x": 402, "y": 201, "w": 197, "h": 197, "hero": False},
            {"index": 8, "x": 603, "y": 201, "w": 197, "h": 197, "hero": False},
        ],
    },
    {
        "uri": "epix://Template1HD.xur",
        "key": "template1hd",
        "name": "Классика Metro",
        "short": "9 пл.",
        "description": "Классический макет Xbox 360: большой центральный баннер и 8 плиток вокруг",
        "container_w": 822,
        "container_h": 398,
        "slots": [
            {"index": 1, "x": 0,   "y": 0,   "w": 174, "h": 130, "hero": False},
            {"index": 2, "x": 178, "y": 0,   "w": 466, "h": 264, "hero": True},
            {"index": 3, "x": 648, "y": 0,   "w": 174, "h": 130, "hero": False},
            {"index": 4, "x": 0,   "y": 134, "w": 174, "h": 130, "hero": False},
            {"index": 5, "x": 648, "y": 134, "w": 174, "h": 130, "hero": False},
            {"index": 6, "x": 0,   "y": 268, "w": 174, "h": 130, "hero": False},
            {"index": 7, "x": 178, "y": 268, "w": 231, "h": 130, "hero": False},
            {"index": 8, "x": 412, "y": 268, "w": 231, "h": 130, "hero": False},
            {"index": 9, "x": 648, "y": 268, "w": 174, "h": 130, "hero": False},
        ],
    },
    {
        "uri": "epix://Template17HD.xur",
        "key": "template17hd",
        "name": "Герой по центру",
        "short": "6 пл.",
        "description": "3 плитки слева, крупный квадрат в центре и 2 плитки справа",
        "container_w": 777,
        "container_h": 398,
        "slots": [
            {"index": 1, "x": 0,   "y": 0,   "w": 174, "h": 130, "hero": False},
            {"index": 2, "x": 178, "y": 0,   "w": 398, "h": 398, "hero": True},
            {"index": 3, "x": 580, "y": 0,   "w": 197, "h": 197, "hero": False},
            {"index": 4, "x": 0,   "y": 134, "w": 174, "h": 130, "hero": False},
            {"index": 5, "x": 0,   "y": 268, "w": 174, "h": 130, "hero": False},
            {"index": 6, "x": 580, "y": 201, "w": 197, "h": 197, "hero": False},
        ],
    },
    {
        "uri": "epix://Template4HD.xur",
        "key": "template4hd",
        "name": "3 слева + 2×2",
        "short": "7 пл.",
        "description": "Узкий столбец из 3 плиток слева и сетка 2×2 широких плиток справа",
        "container_w": 708,
        "container_h": 398,
        "slots": [
            {"index": 1, "x": 0,   "y": 0,   "w": 174, "h": 130, "hero": False},
            {"index": 2, "x": 178, "y": 0,   "w": 263, "h": 197, "hero": False},
            {"index": 3, "x": 445, "y": 0,   "w": 263, "h": 197, "hero": False},
            {"index": 4, "x": 0,   "y": 134, "w": 174, "h": 130, "hero": False},
            {"index": 5, "x": 0,   "y": 268, "w": 174, "h": 130, "hero": False},
            {"index": 6, "x": 178, "y": 201, "w": 263, "h": 197, "hero": False},
            {"index": 7, "x": 445, "y": 201, "w": 263, "h": 197, "hero": False},
        ],
    },
    {
        "uri": "epix://Template16HD.xur",
        "key": "template16hd",
        "name": "Герой слева + 2×2",
        "short": "5 пл.",
        "description": "Большой квадрат слева и 4 квадратные плитки справа",
        "container_w": 800,
        "container_h": 398,
        "slots": [
            {"index": 1, "x": 0,   "y": 0,   "w": 398, "h": 398, "hero": True},
            {"index": 2, "x": 402, "y": 0,   "w": 197, "h": 197, "hero": False},
            {"index": 3, "x": 603, "y": 0,   "w": 197, "h": 197, "hero": False},
            {"index": 4, "x": 402, "y": 201, "w": 197, "h": 197, "hero": False},
            {"index": 5, "x": 603, "y": 201, "w": 197, "h": 197, "hero": False},
        ],
    },
    {
        "uri": "epix://TemplateOffline1HD.xur",
        "key": "templateoffline1hd",
        "name": "Офлайн-классика",
        "short": "4 пл.",
        "description": "3 плитки слева и огромный главный блок справа (как стоковый офлайн)",
        "container_w": 818,
        "container_h": 398,
        "slots": [
            {"index": 1, "x": 0,   "y": 0,   "w": 174, "h": 130, "hero": False},
            {"index": 2, "x": 178, "y": 0,   "w": 640, "h": 398, "hero": True},
            {"index": 3, "x": 0,   "y": 134, "w": 174, "h": 130, "hero": False},
            {"index": 4, "x": 0,   "y": 268, "w": 174, "h": 130, "hero": False},
        ],
    },
]

TEMPLATE_BY_KEY = {t["key"]: t for t in TEMPLATES}


def get_template(uri_or_key: str) -> dict:
    raw = (uri_or_key or "").strip().lower()
    if raw.startswith("epix://"):
        raw = raw[7:]
    if raw.endswith(".xur"):
        raw = raw[:-4]
    return TEMPLATE_BY_KEY.get(raw, TEMPLATES[0])


# Verified Russian display strings for stock %EvResStr(...)% macros
RES_STRINGS: dict[str, str] = {
    "%EvResStr(IDS_CHANNEL_HOME_VUI_DISPLAY)%": "домашняя",
    "%EvResStr(IDS_CHANNEL_GAMES_VUI_DISPLAY)%": "игры",
    "%EvResStr(IDS_CHANNEL_APPS_VUI_DISPLAY)%": "приложения",
    "%EvResStr(IDS_CHANNEL_VIDEO_VUI_DISPLAY)%": "видео",
    "%EvResStr(IDS_CHANNEL_SETTINGS_VUI_DISPLAY)%": "настройки",
    "%EvResStr(IDS_SLOT_GAMES_COLLECTION_VUI_DISPLAY)%": "Мои игры",
    "%EvResStr(IDS_SLOT_APPS_COLLECTION_VUI_DISPLAY)%": "Мои приложения",
    "%EvResStr(IDS_SLOT_VIDEO_COLLECTION_VUI_DISPLAY)%": "Видео",
    "%EvResStr(IDS_SLOT_QUICKPLAY_VUI_DISPLAY)%": "Недавние",
    "%EvResStr(IDS_SLOT_PINS_VUI_DISPLAY)%": "Закрепления",
    "%EvResStr(IDS_SLOT_SETTINGS_SYSTEM_VUI_DISPLAY)%": "Система",
    "%EvResStr(IDS_SLOT_SETTINGS_PROFILE_VUI_DISPLAY)%": "Профиль",
    "%EvResStr(IDS_SLOT_SETTINGS_PREFERENCES_VUI_DISPLAY)%": "Предпочтения",
    "%EvResStr(IDS_SLOT_SETTINGS_FAMILY_VUI_DISPLAY)": "Семейные настройки",
    "%EvResStr(IDS_SLOT_SETTINGS_FAMILY_VUI_DISPLAY)%": "Семейные настройки",
    "%EvResStr(IDS_SLOT_SETTINGS_TURNOFF_VUI_DISPLAY)%": "Выключить",
    "%EvComResStr(IDS_LIVE_CONNECT_VUI_DISPLAY)%": "Xbox Live",
}


def resolve_display_text(text: str) -> str:
    if not text:
        return ""
    if text in RES_STRINGS:
        return RES_STRINGS[text]
    m = re.match(r"%Ev(?:Com)?ResStr\(([A-Z0-9_]+)\)%?", text)
    if m:
        return m.group(1).replace("IDS_", "").replace("_VUI_DISPLAY", "").replace("_", " ").title()
    return text


# Verified built-in common://ico_64x_*.png icons from dash.xex XUIZ #25
ICONS: list[dict] = [
    # Игры
    {"path": "common://ico_64x_controller.png", "label": "Геймпад", "cat": "Игры", "glyph": "gamepad"},
    {"path": "common://ico_64x_games.png", "label": "Игры", "cat": "Игры", "glyph": "gamepad"},
    {"path": "common://ico_64x_installedgame.png", "label": "Установленные", "cat": "Игры", "glyph": "disc"},
    {"path": "common://ico_64x_gamedemo.png", "label": "Демо", "cat": "Игры", "glyph": "star"},
    {"path": "common://ico_64x_gameAddOn.png", "label": "Дополнения", "cat": "Игры", "glyph": "plus"},
    {"path": "common://ico_64x_gamevideos.png", "label": "Трейлеры", "cat": "Игры", "glyph": "video"},
    {"path": "common://ico_64x_gond.png", "label": "Games on Demand", "cat": "Игры", "glyph": "disc"},
    {"path": "common://ico_64x_JoinGame.png", "label": "Присоединиться", "cat": "Игры", "glyph": "play"},
    {"path": "common://ico_64x_rewards.png", "label": "Награды", "cat": "Игры", "glyph": "star"},
    {"path": "common://ico_64x_Popular.png", "label": "Популярное", "cat": "Игры", "glyph": "star"},
    {"path": "common://ico_64x_NewReleases.png", "label": "Новинки", "cat": "Игры", "glyph": "spark"},
    # Приложения и магазин
    {"path": "common://ico_64x_Marketplace.png", "label": "Магазин", "cat": "Приложения", "glyph": "bag"},
    {"path": "common://ico_64x_Apps.png", "label": "Приложения", "cat": "Приложения", "glyph": "grid"},
    {"path": "common://ico_64x_Manage.png", "label": "Инструменты", "cat": "Приложения", "glyph": "wrench"},
    {"path": "common://ico_64x_Search.png", "label": "Поиск", "cat": "Приложения", "glyph": "search"},
    {"path": "common://ico_64x_overlay_bookmark.png", "label": "Закладка", "cat": "Приложения", "glyph": "pin"},
    {"path": "common://ico_64x_overlay_unbookmark.png", "label": "Убрать закл.", "cat": "Приложения", "glyph": "pin"},
    {"path": "common://ico_64x_overlay_notinterested.png", "label": "Скрыть", "cat": "Приложения", "glyph": "ban"},
    {"path": "common://ico_64x_Gift.png", "label": "Подарок", "cat": "Приложения", "glyph": "gift"},
    {"path": "common://ico_64x_Calendar.png", "label": "Календарь", "cat": "Приложения", "glyph": "clock"},
    {"path": "common://ico_64x_clock.png", "label": "Недавние", "cat": "Приложения", "glyph": "clock"},
    {"path": "common://ico_64x_Studios.png", "label": "Студии", "cat": "Приложения", "glyph": "star"},
    {"path": "common://ico_64x_addEditText.png", "label": "Редактировать", "cat": "Приложения", "glyph": "edit"},
    {"path": "common://ico_64x_Question.png", "label": "Справка", "cat": "Приложения", "glyph": "help"},
    {"path": "common://ico_64x_warning.png", "label": "Внимание", "cat": "Приложения", "glyph": "alert"},
    {"path": "common://ico_64x_AvatarMarketplace.png", "label": "Маг. аватаров", "cat": "Приложения", "glyph": "bag"},
    {"path": "common://ico_64x_CustomAvatar.png", "label": "Аватар", "cat": "Приложения", "glyph": "user"},
    # Система
    {"path": "common://ico_64x_console.png", "label": "Консоль", "cat": "Система", "glyph": "console"},
    {"path": "common://ico_64x_Setting.png", "label": "Настройки", "cat": "Система", "glyph": "gear"},
    {"path": "common://ico_64x_SettingsPreferences.png", "label": "Предпочтения", "cat": "Система", "glyph": "sliders"},
    {"path": "common://ico_64x_changeTheme.png", "label": "Тема / Макет", "cat": "Система", "glyph": "layout"},
    {"path": "common://ico_64x_AllDevices.png", "label": "Хранилище", "cat": "Система", "glyph": "hdd"},
    {"path": "common://ico_64x_BuiltInMU.png", "label": "Память", "cat": "Система", "glyph": "hdd"},
    {"path": "common://ico_64x_HD.png", "label": "HD-экран", "cat": "Система", "glyph": "tv"},
    {"path": "common://ico_64x_TurnOff.png", "label": "Питание", "cat": "Система", "glyph": "power"},
    {"path": "common://ico_64x_Back.png", "label": "Назад", "cat": "Система", "glyph": "back"},
    {"path": "common://ico_64x_cancel.png", "label": "Отмена", "cat": "Система", "glyph": "close"},
    {"path": "common://ico_64x_family.png", "label": "Семья", "cat": "Система", "glyph": "family"},
    {"path": "common://ico_64x_parentalControl.png", "label": "Родит. контр.", "cat": "Система", "glyph": "shield"},
    {"path": "common://ico_64x_privacy.png", "label": "Приватность", "cat": "Система", "glyph": "lock"},
    {"path": "common://ico_64x_kinect_device.png", "label": "Kinect", "cat": "Система", "glyph": "sensor"},
    {"path": "common://ico_64x_PC_white.png", "label": "ПК", "cat": "Система", "glyph": "pc"},
    # Медиа
    {"path": "common://ico_64x_video.png", "label": "Видео", "cat": "Медиа", "glyph": "video"},
    {"path": "common://ico_64x_movie.png", "label": "Фильмы", "cat": "Медиа", "glyph": "video"},
    {"path": "common://ico_64x_watch_movies.png", "label": "Смотреть", "cat": "Медиа", "glyph": "play"},
    {"path": "common://ico_64x_TV.png", "label": "ТВ", "cat": "Медиа", "glyph": "tv"},
    {"path": "common://ico_64x_mtv.png", "label": "MTV", "cat": "Медиа", "glyph": "tv"},
    {"path": "common://ico_64x_SongFile.png", "label": "Музыка", "cat": "Медиа", "glyph": "music"},
    {"path": "common://ico_64x_groove.png", "label": "Groove", "cat": "Медиа", "glyph": "music"},
    {"path": "common://ico_64x_ZuneLogo.png", "label": "Zune", "cat": "Медиа", "glyph": "music"},
    {"path": "common://ico_64x_pic.png", "label": "Изображения", "cat": "Медиа", "glyph": "image"},
    # Сеть и профиль
    {"path": "common://ico_64x_network.png", "label": "Сеть", "cat": "Сеть", "glyph": "wifi"},
    {"path": "common://ico_64x_internet.png", "label": "Интернет", "cat": "Сеть", "glyph": "globe"},
    {"path": "common://ico_64x_globe.png", "label": "Глобус", "cat": "Сеть", "glyph": "globe"},
    {"path": "common://ico_64x_your_profile.png", "label": "Профиль", "cat": "Сеть", "glyph": "user"},
    {"path": "common://ico_64x_AccountManagement.png", "label": "Аккаунт", "cat": "Сеть", "glyph": "user"},
    {"path": "common://ico_64x_SignIn.png", "label": "Вход", "cat": "Сеть", "glyph": "user"},
    {"path": "common://ico_64x_SkipSignIn.png", "label": "Без входа", "cat": "Сеть", "glyph": "user"},
    {"path": "common://ico_64x_ChangeGamertag.png", "label": "Тег игрока", "cat": "Сеть", "glyph": "user"},
    {"path": "common://ico_64x_AddFriends.png", "label": "Друзья", "cat": "Сеть", "glyph": "family"},
    {"path": "common://ico_64x_ActivityFeed.png", "label": "Лента", "cat": "Сеть", "glyph": "list"},
    {"path": "common://ico_64x_Chat.png", "label": "Чат", "cat": "Сеть", "glyph": "chat"},
    {"path": "common://ico_64x_Messages.png", "label": "Сообщения", "cat": "Сеть", "glyph": "chat"},
    {"path": "common://ico_64x_StartParty.png", "label": "Команда", "cat": "Сеть", "glyph": "family"},
    {"path": "common://ico_64x_InviteParty.png", "label": "Пригласить", "cat": "Сеть", "glyph": "plus"},
    {"path": "common://ico_64x_LeaveParty.png", "label": "Выйти", "cat": "Сеть", "glyph": "back"},
    {"path": "common://ico_64x_Beacon.png", "label": "Маяк", "cat": "Сеть", "glyph": "wifi"},
    {"path": "common://Ico_64x_AZ.png", "label": "А–Я", "cat": "Навигация", "glyph": "list"},
]

ICON_GLYPH_MAP = {ic["path"].lower(): ic["glyph"] for ic in ICONS}


ACTION_PRESETS: list[dict] = [
    {"id": "disc", "label": "Диск в приводе (DiscInTray)", "kind": "definition", "definitionpath": "slot://DiscInTray"},
    {"id": "games", "label": "Мои игры", "kind": "cmd", "cmd": "EcNavToURI", "param": "gameslibrary:_RootTitle=%slot_description%;", "icon": "common://ico_64x_controller.png", "default_desc": "Мои игры", "default_name": "My Games"},
    {"id": "recent", "label": "Недавние (Quickplay)", "kind": "cmd", "cmd": "EcNavToURI", "param": "contentlibrary:_SlotCount=10;SortOrder=2;_Launch=true;_Quickplay", "icon": "common://ico_64x_clock.png", "default_desc": "Недавние", "default_name": "Recent"},
    {"id": "apps", "label": "Мои приложения", "kind": "cmd", "cmd": "EcNavToURI", "param": "applibrary:_LibraryType=apps;", "icon": "common://ico_64x_Apps.png", "default_desc": "Приложения", "default_name": "Apps"},
    {"id": "store", "label": "Магазин Metro360", "kind": "cmd", "cmd": "EcNavToLocalEpixManifest", "param": "epix://metro360_store.xml", "icon": "common://ico_64x_Marketplace.png", "default_desc": "Магазин", "default_name": "Store"},
    {"id": "layouts", "label": "Макет дашборда (Переключатель)", "kind": "cmd", "cmd": "EcNavToLocalEpixManifest", "param": "epix://metro360_layouts.xml", "icon": "common://ico_64x_changeTheme.png", "default_desc": "Макет дашборда", "default_name": "Layouts"},
    {"id": "system", "label": "Системные настройки", "kind": "cmd", "cmd": "EcNavToSettings", "param": "", "icon": "common://ico_64x_console.png", "default_desc": "Система", "default_name": "System", "controller": True},
    {"id": "storage", "label": "Хранилище (Memory.xzp)", "kind": "cmd", "cmd": "EcNavToSceneInApp", "param": "Memory.xzp", "param2": "DeviceSelector.xur", "icon": "common://ico_64x_AllDevices.png", "default_desc": "Хранилище", "default_name": "Storage", "controller": True},
    {"id": "network", "label": "Сеть (Network.xzp)", "kind": "cmd", "cmd": "EcNavToSceneInApp", "param": "Network.xzp", "param2": "NetworkMain.xur", "icon": "common://ico_64x_network.png", "default_desc": "Сеть", "default_name": "Network", "controller": True},
    {"id": "profile", "label": "Профиль", "kind": "cmd", "cmd": "EcShowGamerCard", "param": "", "icon": "common://ico_64x_pic.png", "default_desc": "Профиль", "default_name": "Profile", "controller": True},
    {"id": "prefs", "label": "Предпочтения", "kind": "cmd", "cmd": "EcShowOptionsUI", "param": "", "icon": "common://ico_64x_SettingsPreferences.png", "default_desc": "Предпочтения", "default_name": "Preferences", "controller": True},
    {"id": "family", "label": "Семейные настройки", "kind": "cmd", "cmd": "EcNavToFamilySettings", "param": "", "icon": "common://ico_64x_family.png", "default_desc": "Семейные настройки", "default_name": "Family", "controller": True},
    {"id": "video", "label": "Видео", "kind": "cmd", "cmd": "EcNavToVideoLibrary", "param": "", "icon": "common://ico_64x_video.png", "default_desc": "Видео", "default_name": "Video"},
    {"id": "music", "label": "Музыка", "kind": "cmd", "cmd": "EcNavToMusicLibrary", "param": "", "icon": "common://ico_64x_SongFile.png", "default_desc": "Музыка", "default_name": "Music"},
    {"id": "pictures", "label": "Изображения", "kind": "cmd", "cmd": "EcNavToPictureLibrary", "param": "", "icon": "common://ico_64x_pic.png", "default_desc": "Изображения", "default_name": "Pictures"},
    {"id": "xex", "label": "Запуск .xex программы", "kind": "cmd", "cmd": "EcLaunchLocalTitle", "param": "hdd1:\\Utils\\Omni360.xex", "icon": "common://ico_64x_Manage.png", "default_desc": "Программа", "default_name": "LaunchXex"},
    {"id": "reload", "label": "Перезагрузить дашборд (@reload)", "kind": "cmd", "cmd": "EcLaunchLocalTitle", "param": "@reload", "icon": "common://ico_64x_changeTheme.png", "default_desc": "Обновить даш", "default_name": "ReloadDash"},
    {"id": "reboot", "label": "Перезагрузка консоли (@reboot)", "kind": "cmd", "cmd": "EcLaunchLocalTitle", "param": "@reboot", "icon": "common://ico_64x_Setting.png", "default_desc": "Перезагрузка", "default_name": "Reboot"},
    {"id": "shutdown", "label": "Выключить консоль", "kind": "cmd", "cmd": "EcShutdownConsole", "param": "", "icon": "common://ico_64x_TurnOff.png", "default_desc": "Выключить", "default_name": "Turn Off"},
    {"id": "back", "label": "Назад", "kind": "cmd", "cmd": "EcNavBack", "param": "", "icon": "common://ico_64x_Back.png", "default_desc": "Назад", "default_name": "Back"},
    {"id": "custom", "label": "Своя команда EpixCmd", "kind": "cmd", "cmd": "EcNavToURI", "param": "", "icon": "common://ico_64x_Question.png", "default_desc": "Плитка", "default_name": "Custom"},
]


def _text(el: ET.Element | None, tag: str, default: str = "") -> str:
    if el is None:
        return default
    child = el.find(tag)
    return (child.text or "").strip() if child is not None else default


def make_slot(
    name: str,
    description: str,
    icon: str,
    cmd: str,
    param: str = "",
    param2: str = "",
    controller_required: bool = False,
    shallowimg: str = "",
    definitionpath: str = "",
    enabled: bool = True,
) -> dict:
    return {
        "name": name,
        "description": description,
        "icon": icon,
        "shallowimg": shallowimg,
        "definitionpath": definitionpath,
        "cmd": cmd,
        "param": param,
        "param2": param2,
        "controller_required": bool(controller_required),
        "enabled": bool(enabled),
    }


def make_disc_slot() -> dict:
    return make_slot(
        name="DiscInTray",
        description="Диск в приводе",
        icon="common://ico_64x_installedgame.png",
        cmd="",
        definitionpath="slot://DiscInTray",
    )


def parse_dashhome_xml(xml_str: str) -> dict:
    root = ET.fromstring(xml_str.lstrip("\ufeff").strip())
    manifest_id = _text(root, "id", "nuihub")
    default_ch = _text(root, "defaultchannelid", "HOME")
    channels = []

    for ch_el in root.findall("channel"):
        ch_id = _text(ch_el, "id", "HOME")
        cdef = ch_el.find("channeldef")
        if cdef is None:
            continue
        template = cdef.attrib.get("layouttemplate", "epix://template6hd.xur")
        desc = _text(cdef, "description", ch_id)
        vui_context = ""
        meta = ch_el.find("metadata")
        if meta is not None:
            for prop in meta.findall("property"):
                if _text(prop, "name") == "VuiContext":
                    vui_context = _text(prop, "value")

        slots = []
        for sg in cdef.findall("slotgroup"):
            # Pick the first enabled/primary <slot>
            sl_el = sg.find("slot")
            if sl_el is None:
                continue
            defpath = _text(sl_el, "definitionpath")
            if defpath:
                slots.append(
                    make_slot(
                        name="DiscInTray" if "DiscInTray" in defpath else "Slot",
                        description="Диск в приводе" if "DiscInTray" in defpath else defpath,
                        icon="common://ico_64x_installedgame.png",
                        cmd="",
                        definitionpath=defpath,
                    )
                )
                continue

            name = _text(sl_el, "name", "Tile")
            sdesc = _text(sl_el, "description", name)
            ctrl = sl_el.attrib.get("showcontrollerrequired", "").lower() == "yes"
            enabled = True
            smeta = sl_el.find("metadata")
            if smeta is not None:
                for prop in smeta.findall("property"):
                    if _text(prop, "name").lower() == "enabled" and _text(prop, "value").lower() == "no":
                        enabled = False

            deep = sl_el.find("deepasset")
            icon = _text(deep, "param", "") if deep is not None else ""
            shallowimg = _text(sl_el, "shallowimg", "")
            onclick = sl_el.find("onclick")
            cmd = _text(onclick, "cmd", "") if onclick is not None else ""
            param = _text(onclick, "param", "") if onclick is not None else ""
            param2 = _text(onclick, "param2", "") if onclick is not None else ""

            slots.append(
                make_slot(
                    name=name,
                    description=sdesc,
                    icon=icon,
                    cmd=cmd,
                    param=param,
                    param2=param2,
                    controller_required=ctrl,
                    shallowimg=shallowimg,
                    enabled=enabled,
                )
            )

        channels.append(
            {
                "id": ch_id,
                "description": desc,
                "template": template,
                "vui_context": vui_context,
                "slots": slots,
            }
        )

    return {
        "id": manifest_id,
        "defaultchannelid": default_ch,
        "channels": channels,
    }


def _xe(s: str) -> str:
    return xml_escape(s or "", {'"': "&quot;", "'": "&apos;"})


def build_dashhome_xml(model: dict) -> str:
    manifest_id = (model.get("id") or "nuihub").strip()
    channels = model.get("channels") or []
    default_ch = (model.get("defaultchannelid") or (channels[0]["id"] if channels else "HOME")).strip()

    lines = [
        '<?xml version="1.0" encoding="utf-8"?>',
        "<manifest>",
        f"    <id>{_xe(manifest_id)}</id>",
        f"    <defaultchannelid>{_xe(default_ch)}</defaultchannelid>",
    ]

    for ch in channels:
        ch_id = (ch.get("id") or "CHANNEL").strip()
        ch_desc = (ch.get("description") or ch_id).strip()
        tpl = get_template(ch.get("template") or "epix://template6hd.xur")["uri"]
        vui_ctx = (ch.get("vui_context") or "").strip()

        lines.append("")
        lines.append(f"    <!-- {ch_id} -->")
        lines.append("    <channel>")
        lines.append(f"        <id>{_xe(ch_id)}</id>")
        if vui_ctx:
            lines.append("        <metadata>")
            lines.append("            <property>")
            lines.append("                <name>VuiContext</name>")
            lines.append(f"                <value>{_xe(vui_ctx)}</value>")
            lines.append("            </property>")
            lines.append("        </metadata>")
        lines.append(f'        <channeldef layouttemplate="{_xe(tpl)}">')
        lines.append(f"            <description>{_xe(ch_desc)}</description>")

        max_slots = len(get_template(tpl)["slots"])
        for slot in (ch.get("slots") or [])[:max_slots]:
            lines.append("            <slotgroup>")
            defpath = (slot.get("definitionpath") or "").strip()
            if defpath:
                lines.append("                <slot>")
                lines.append(f"                    <definitionpath>{_xe(defpath)}</definitionpath>")
                lines.append("                </slot>")
                lines.append("            </slotgroup>")
                continue

            ctrl_attr = ' showcontrollerrequired="Yes"' if slot.get("controller_required") else ""
            name = (slot.get("name") or "Tile").strip()
            sdesc = (slot.get("description") or name).strip()
            icon = (slot.get("icon") or "").strip()
            shallowimg = (slot.get("shallowimg") or "").strip()
            cmd = (slot.get("cmd") or "").strip()
            param = (slot.get("param") or "").strip()
            param2 = (slot.get("param2") or "").strip()
            enabled = slot.get("enabled", True)

            lines.append(f"                <slot{ctrl_attr}>")
            lines.append(f"                    <name>{_xe(name)}</name>")
            lines.append(f"                    <description>{_xe(sdesc)}</description>")
            if not enabled:
                lines.append("                    <metadata>")
                lines.append("                        <property>")
                lines.append("                            <name>enabled</name>")
                lines.append("                            <value>no</value>")
                lines.append("                        </property>")
                lines.append("                    </metadata>")
            if shallowimg:
                lines.append(f"                    <shallowimg>{_xe(shallowimg)}</shallowimg>")
            elif icon:
                lines.append("                    <deepasset>")
                lines.append("                        <format>EpixScene</format>")
                lines.append("                        <path>EsLiveTile</path>")
                lines.append(f"                        <param>{_xe(icon)}</param>")
                lines.append("                    </deepasset>")
            if cmd and enabled:
                lines.append("                    <onclick>")
                lines.append("                        <button>A</button>")
                lines.append("                        <action>EpixCmd</action>")
                lines.append(f"                        <cmd>{_xe(cmd)}</cmd>")
                if param:
                    lines.append(f"                        <param>{_xe(param)}</param>")
                if param2:
                    lines.append(f"                        <param2>{_xe(param2)}</param2>")
                lines.append("                    </onclick>")
            lines.append("                </slot>")
            lines.append("            </slotgroup>")

        lines.append("        </channeldef>")
        lines.append("    </channel>")

    lines.append("</manifest>")
    return "\n".join(lines) + "\n"


def sanitize_preset_id(raw: str) -> str:
    slug = re.sub(r"[^a-zA-Z0-9_-]+", "_", (raw or "").strip().lower()).strip("_")
    return slug[:40] or "custom_layout"


def build_layouts_manifest_xml(presets: list[dict]) -> str:
    """Build native dash.xex Metro manifest for Settings -> Макет дашборда with visual previews."""
    pages = []
    # 1 Back tile + up to 7 preset tiles per page (template6hd.xur has 8 slots)
    chunk_size = 7
    if not presets:
        pages.append([])
    else:
        for i in range(0, len(presets), chunk_size):
            pages.append(presets[i : i + chunk_size])

    channels = []
    for idx, page in enumerate(pages):
        ch_id = "LAYOUTS" if idx == 0 else f"LAYOUTS_{idx + 1}"
        ch_desc = "Макеты" if idx == 0 else f"Макеты {idx + 1}"
        slots = [
            make_slot(
                name="Back",
                description="Назад",
                icon="common://ico_64x_Back.png",
                cmd="EcNavBack",
            )
        ]
        for p in page:
            pid = p["id"]
            fname = p.get("file") or f"{pid}.xml"
            title = p.get("title") or pid
            preview = p.get("preview") or f"{pid}.jpg"
            slots.append(
                make_slot(
                    name=pid,
                    description=title,
                    icon="",
                    shallowimg=f"epix://metro360_previews/{preview}",
                    cmd="EcLaunchLocalTitle",
                    param=f"@layout:{fname}",
                )
            )
        channels.append(
            {
                "id": ch_id,
                "description": ch_desc,
                "template": "epix://template6hd.xur",
                "vui_context": "",
                "slots": slots,
            }
        )

    return build_dashhome_xml(
        {
            "id": "metro360layouts",
            "defaultchannelid": "LAYOUTS",
            "channels": channels,
        }
    )


def load_presets_index() -> list[dict]:
    if not os.path.isfile(PRESETS_INDEX_PATH):
        return []
    with open(PRESETS_INDEX_PATH, "r", encoding="utf-8") as f:
        data = json.load(f)
    return data if isinstance(data, list) else []


def save_presets_index(presets: list[dict]) -> None:
    os.makedirs(LAYOUTS_DIR, exist_ok=True)
    with open(PRESETS_INDEX_PATH, "w", encoding="utf-8") as f:
        json.dump(presets, f, ensure_ascii=False, indent=2)
