using System;
using System.Collections.Generic;
using System.Linq;
using System.Text.RegularExpressions;
using Metro360Studio.Models;

namespace Metro360Studio.Services;

public static class Catalog
{
    // Exact pixel-verified geometry extracted from dash.xex 2.0.17559.0 XUR8 headers.
    public static readonly IReadOnlyList<TemplateDef> Templates = new List<TemplateDef>
    {
        new(
            "epix://template6hd.xur", "template6hd", "Сетка 4×2", "4×2",
            "Ровная сетка из 8 квадратных плиток", 800, 398,
            new[]
            {
                new SlotRect(1, 0,   0,   197, 197),
                new SlotRect(2, 201, 0,   197, 197),
                new SlotRect(3, 402, 0,   197, 197),
                new SlotRect(4, 603, 0,   197, 197),
                new SlotRect(5, 0,   201, 197, 197),
                new SlotRect(6, 201, 201, 197, 197),
                new SlotRect(7, 402, 201, 197, 197),
                new SlotRect(8, 603, 201, 197, 197),
            }),
        new(
            "epix://Template1HD.xur", "template1hd", "Классика Metro", "9 пл.",
            "Большой центральный баннер и 8 плиток вокруг", 822, 398,
            new[]
            {
                new SlotRect(1, 0,   0,   174, 130),
                new SlotRect(2, 178, 0,   466, 264, true),
                new SlotRect(3, 648, 0,   174, 130),
                new SlotRect(4, 0,   134, 174, 130),
                new SlotRect(5, 648, 134, 174, 130),
                new SlotRect(6, 0,   268, 174, 130),
                new SlotRect(7, 178, 268, 231, 130),
                new SlotRect(8, 412, 268, 231, 130),
                new SlotRect(9, 648, 268, 174, 130),
            }),
        new(
            "epix://Template17HD.xur", "template17hd", "Герой по центру", "6 пл.",
            "3 плитки слева, крупный квадрат в центре и 2 справа", 777, 398,
            new[]
            {
                new SlotRect(1, 0,   0,   174, 130),
                new SlotRect(2, 178, 0,   398, 398, true),
                new SlotRect(3, 580, 0,   197, 197),
                new SlotRect(4, 0,   134, 174, 130),
                new SlotRect(5, 0,   268, 174, 130),
                new SlotRect(6, 580, 201, 197, 197),
            }),
        new(
            "epix://Template4HD.xur", "template4hd", "3 слева + 2×2", "7 пл.",
            "3 узкие плитки слева и 2×2 широких справа", 708, 398,
            new[]
            {
                new SlotRect(1, 0,   0,   174, 130),
                new SlotRect(2, 178, 0,   263, 197),
                new SlotRect(3, 445, 0,   263, 197),
                new SlotRect(4, 0,   134, 174, 130),
                new SlotRect(5, 0,   268, 174, 130),
                new SlotRect(6, 178, 201, 263, 197),
                new SlotRect(7, 445, 201, 263, 197),
            }),
        new(
            "epix://Template16HD.xur", "template16hd", "Герой слева + 2×2", "5 пл.",
            "Большой квадрат слева и 4 квадратные плитки справа", 800, 398,
            new[]
            {
                new SlotRect(1, 0,   0,   398, 398, true),
                new SlotRect(2, 402, 0,   197, 197),
                new SlotRect(3, 603, 0,   197, 197),
                new SlotRect(4, 402, 201, 197, 197),
                new SlotRect(5, 603, 201, 197, 197),
            }),
        new(
            "epix://TemplateOffline1HD.xur", "templateoffline1hd", "Офлайн-классика", "4 пл.",
            "3 плитки слева и огромный блок справа", 818, 398,
            new[]
            {
                new SlotRect(1, 0,   0,   174, 130),
                new SlotRect(2, 178, 0,   640, 398, true),
                new SlotRect(3, 0,   134, 174, 130),
                new SlotRect(4, 0,   268, 174, 130),
            }),
    };

    public static TemplateDef GetTemplate(string? uriOrKey)
    {
        var raw = (uriOrKey ?? "").Trim().ToLowerInvariant();
        if (raw.StartsWith("epix://", StringComparison.Ordinal)) raw = raw[7..];
        if (raw.EndsWith(".xur", StringComparison.Ordinal)) raw = raw[..^4];
        return Templates.FirstOrDefault(t => t.Key == raw) ?? Templates[0];
    }

    public static readonly IReadOnlyDictionary<string, string> ResStrings =
        new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
        {
            ["%EvResStr(IDS_CHANNEL_HOME_VUI_DISPLAY)%"] = "домашняя",
            ["%EvResStr(IDS_CHANNEL_GAMES_VUI_DISPLAY)%"] = "игры",
            ["%EvResStr(IDS_CHANNEL_APPS_VUI_DISPLAY)%"] = "приложения",
            ["%EvResStr(IDS_CHANNEL_VIDEO_VUI_DISPLAY)%"] = "видео",
            ["%EvResStr(IDS_CHANNEL_SETTINGS_VUI_DISPLAY)%"] = "настройки",
            ["%EvResStr(IDS_SLOT_GAMES_COLLECTION_VUI_DISPLAY)%"] = "Мои игры",
            ["%EvResStr(IDS_SLOT_APPS_COLLECTION_VUI_DISPLAY)%"] = "Мои приложения",
            ["%EvResStr(IDS_SLOT_VIDEO_COLLECTION_VUI_DISPLAY)%"] = "Видео",
            ["%EvResStr(IDS_SLOT_QUICKPLAY_VUI_DISPLAY)%"] = "Недавние",
            ["%EvResStr(IDS_SLOT_PINS_VUI_DISPLAY)%"] = "Закрепления",
            ["%EvResStr(IDS_SLOT_SETTINGS_SYSTEM_VUI_DISPLAY)%"] = "Система",
            ["%EvResStr(IDS_SLOT_SETTINGS_PROFILE_VUI_DISPLAY)%"] = "Профиль",
            ["%EvResStr(IDS_SLOT_SETTINGS_PREFERENCES_VUI_DISPLAY)%"] = "Предпочтения",
            ["%EvResStr(IDS_SLOT_SETTINGS_FAMILY_VUI_DISPLAY)"] = "Семейные настройки",
            ["%EvResStr(IDS_SLOT_SETTINGS_FAMILY_VUI_DISPLAY)%"] = "Семейные настройки",
            ["%EvResStr(IDS_SLOT_SETTINGS_TURNOFF_VUI_DISPLAY)%"] = "Выключить",
            ["%EvComResStr(IDS_LIVE_CONNECT_VUI_DISPLAY)%"] = "Xbox Live",
        };

    public static string ResolveDisplayText(string? text) => ResolveDisplayText(text, Loc.Current);

    public static string ResolveDisplayText(string? text, AppLang lang)
    {
        if (string.IsNullOrEmpty(text)) return "";
        if (ResStrings.TryGetValue(text, out var mapped))
            return lang == AppLang.Ru ? mapped : TranslateToEnglish(mapped);
        var m = Regex.Match(text, @"%Ev(?:Com)?ResStr\(([A-Z0-9_]+)\)%?");
        if (m.Success)
            return m.Groups[1].Value.Replace("IDS_", "").Replace("_VUI_DISPLAY", "").Replace('_', ' ');
        return lang == AppLang.Ru ? TranslateToRussian(text) : TranslateToEnglish(text);
    }

    private static readonly (string Ru, string En)[] BuiltInTranslations =
    {
        ("домашняя", "home"),
        ("игры", "games"),
        ("приложения", "apps"),
        ("видео", "video"),
        ("настройки", "settings"),
        ("Мои игры", "My Games"),
        ("Мои приложения", "My Apps"),
        ("Недавние", "Recent"),
        ("Приложения", "Apps"),
        ("Магазин", "Store"),
        ("Макет дашборда", "Dashboard Layout"),
        ("Редактор макета", "Layout Editor"),
        ("Хранилище", "Storage"),
        ("Сеть", "Network"),
        ("Система", "System"),
        ("Профиль", "Profile"),
        ("Предпочтения", "Preferences"),
        ("Семейные настройки", "Family Settings"),
        ("Семейные", "Family"),
        ("Перезагрузка", "Reboot"),
        ("Обновить даш", "Reload Dash"),
        ("Выключить", "Turn Off"),
        ("Видео", "Video"),
        ("Музыка", "Music"),
        ("Изображения", "Pictures"),
        ("Установленные", "Installed"),
        ("Назад", "Back"),
        ("Диск в приводе", "Disc in Tray"),
        ("Сетка 4×2", "4×2 Grid"),
        ("Сетка 4x2", "4×2 Grid"),
        ("Классика Metro", "Classic Metro"),
        ("Герой по центру", "Center Hero"),
        ("3 слева + 2×2", "3 Left + 2×2"),
        ("Герой слева + 2×2", "Left Hero + 2×2"),
        ("Офлайн-классика", "Classic Offline"),
        ("Минимализм", "Minimal"),
        ("Ровная сетка из 8 быстрых плиток", "Balanced 8-tile quick grid"),
        ("Большой центр и 8 плиток вокруг", "Large center hero + 8 tiles"),
        ("Крупный квадрат в центре + 5 плиток", "Square center hero + 5 tiles"),
        ("Фокус на играх: 1 большой + 4 плитки", "Games-first: 1 hero + 4 tiles"),
        ("Макеты", "Layouts"),
        ("Мои игры+", "My Games+"),
        ("Приложения+", "My Apps+"),
        ("Системная библиотека", "Stock Library"),
        ("игры 2", "games 2"),
        ("приложения 2", "apps 2"),
    };

    public static string TranslateToEnglish(string text)
    {
        foreach (var (ru, en) in BuiltInTranslations)
            if (string.Equals(text, ru, StringComparison.Ordinal)) return en;
        return text;
    }

    public static string TranslateToRussian(string text)
    {
        foreach (var (ru, en) in BuiltInTranslations)
            if (string.Equals(text, en, StringComparison.Ordinal)) return ru;
        return text;
    }

    public static readonly IReadOnlyList<IconDef> Icons = new List<IconDef>
    {
        new("common://ico_64x_controller.png", "Геймпад", "Игры", "gamepad"),
        new("common://ico_64x_games.png", "Игры", "Игры", "gamepad"),
        new("common://ico_64x_installedgame.png", "Установленные", "Игры", "disc"),
        new("common://ico_64x_gamedemo.png", "Демо", "Игры", "star"),
        new("common://ico_64x_gameAddOn.png", "Дополнения", "Игры", "plus"),
        new("common://ico_64x_gamevideos.png", "Трейлеры", "Игры", "video"),
        new("common://ico_64x_gond.png", "Games on Demand", "Игры", "disc"),
        new("common://ico_64x_JoinGame.png", "Присоединиться", "Игры", "play"),
        new("common://ico_64x_rewards.png", "Награды", "Игры", "star"),
        new("common://ico_64x_Popular.png", "Популярное", "Игры", "star"),
        new("common://ico_64x_NewReleases.png", "Новинки", "Игры", "spark"),
        new("common://ico_64x_Marketplace.png", "Магазин", "Приложения", "bag"),
        new("common://ico_64x_Apps.png", "Приложения", "Приложения", "grid"),
        new("common://ico_64x_Manage.png", "Инструменты", "Приложения", "wrench"),
        new("common://ico_64x_Search.png", "Поиск", "Приложения", "search"),
        new("common://ico_64x_overlay_bookmark.png", "Закладка", "Приложения", "pin"),
        new("common://ico_64x_overlay_unbookmark.png", "Убрать закл.", "Приложения", "pin"),
        new("common://ico_64x_overlay_notinterested.png", "Скрыть", "Приложения", "ban"),
        new("common://ico_64x_Gift.png", "Подарок", "Приложения", "gift"),
        new("common://ico_64x_Calendar.png", "Календарь", "Приложения", "clock"),
        new("common://ico_64x_clock.png", "Недавние", "Приложения", "clock"),
        new("common://ico_64x_Studios.png", "Студии", "Приложения", "star"),
        new("common://ico_64x_addEditText.png", "Редактировать", "Приложения", "edit"),
        new("common://ico_64x_Question.png", "Справка", "Приложения", "help"),
        new("common://ico_64x_warning.png", "Внимание", "Приложения", "alert"),
        new("common://ico_64x_AvatarMarketplace.png", "Маг. аватаров", "Приложения", "bag"),
        new("common://ico_64x_CustomAvatar.png", "Аватар", "Приложения", "user"),
        new("common://ico_64x_console.png", "Консоль", "Система", "console"),
        new("common://ico_64x_Setting.png", "Настройки", "Система", "gear"),
        new("common://ico_64x_SettingsPreferences.png", "Предпочтения", "Система", "sliders"),
        new("common://ico_64x_changeTheme.png", "Тема / Макет", "Система", "layout"),
        new("common://ico_64x_AllDevices.png", "Хранилище", "Система", "hdd"),
        new("common://ico_64x_BuiltInMU.png", "Память", "Система", "hdd"),
        new("common://ico_64x_HD.png", "HD-экран", "Система", "tv"),
        new("common://ico_64x_TurnOff.png", "Питание", "Система", "power"),
        new("common://ico_64x_Back.png", "Назад", "Система", "back"),
        new("common://ico_64x_cancel.png", "Отмена", "Система", "close"),
        new("common://ico_64x_family.png", "Семья", "Система", "family"),
        new("common://ico_64x_parentalControl.png", "Родит. контр.", "Система", "shield"),
        new("common://ico_64x_privacy.png", "Приватность", "Система", "lock"),
        new("common://ico_64x_kinect_device.png", "Kinect", "Система", "sensor"),
        new("common://ico_64x_PC_white.png", "ПК", "Система", "pc"),
        new("common://ico_64x_video.png", "Видео", "Медиа", "video"),
        new("common://ico_64x_movie.png", "Фильмы", "Медиа", "video"),
        new("common://ico_64x_watch_movies.png", "Смотреть", "Медиа", "play"),
        new("common://ico_64x_TV.png", "ТВ", "Медиа", "tv"),
        new("common://ico_64x_mtv.png", "MTV", "Медиа", "tv"),
        new("common://ico_64x_SongFile.png", "Музыка", "Медиа", "music"),
        new("common://ico_64x_groove.png", "Groove", "Медиа", "music"),
        new("common://ico_64x_ZuneLogo.png", "Zune", "Медиа", "music"),
        new("common://ico_64x_pic.png", "Изображения", "Медиа", "image"),
        new("common://ico_64x_network.png", "Сеть", "Сеть", "wifi"),
        new("common://ico_64x_internet.png", "Интернет", "Сеть", "globe"),
        new("common://ico_64x_globe.png", "Глобус", "Сеть", "globe"),
        new("common://ico_64x_your_profile.png", "Профиль", "Сеть", "user"),
        new("common://ico_64x_AccountManagement.png", "Аккаунт", "Сеть", "user"),
        new("common://ico_64x_SignIn.png", "Вход", "Сеть", "user"),
        new("common://ico_64x_SkipSignIn.png", "Без входа", "Сеть", "user"),
        new("common://ico_64x_ChangeGamertag.png", "Тег игрока", "Сеть", "user"),
        new("common://ico_64x_AddFriends.png", "Друзья", "Сеть", "family"),
        new("common://ico_64x_ActivityFeed.png", "Лента", "Сеть", "list"),
        new("common://ico_64x_Chat.png", "Чат", "Сеть", "chat"),
        new("common://ico_64x_Messages.png", "Сообщения", "Сеть", "chat"),
        new("common://ico_64x_StartParty.png", "Команда", "Сеть", "family"),
        new("common://ico_64x_InviteParty.png", "Пригласить", "Сеть", "plus"),
        new("common://ico_64x_LeaveParty.png", "Выйти", "Сеть", "back"),
        new("common://ico_64x_Beacon.png", "Маяк", "Сеть", "wifi"),
        new("common://Ico_64x_AZ.png", "А–Я", "Навигация", "list"),
    };

    public static string GlyphForSlot(DashSlot slot)
    {
        if (slot.DefinitionPath.Contains("DiscInTray", StringComparison.OrdinalIgnoreCase))
            return "disc";
        var key = (slot.Icon ?? "").ToLowerInvariant();
        return Icons.FirstOrDefault(i => i.Path.Equals(key, StringComparison.OrdinalIgnoreCase))?.Glyph ?? "grid";
    }

    public static string SvgPathForGlyph(string glyph) => glyph switch
    {
        "disc" => "M12,2A10,10 0 1,0 22,12A10,10 0 0,0 12,2M12,15A3,3 0 1,1 15,12A3,3 0 0,1 12,15Z",
        "gamepad" => "M6.5,7H17.5C20,7 22,9 22,11.5C22,15 20.5,18 18.6,18C17.4,18 16.5,16.7 15.5,15.5H8.5C7.5,16.7 6.6,18 5.4,18C3.5,18 2,15 2,11.5C2,9 4,7 6.5,7M7.5,10.5V9H6V10.5H4.5V12H6V13.5H7.5V12H9V10.5H7.5M15.5,10.8A1.1,1.1 0 1,0 16.6,11.9A1.1,1.1 0 0,0 15.5,10.8M18,9.3A1.1,1.1 0 1,0 19.1,10.4A1.1,1.1 0 0,0 18,9.3Z",
        "bag" => "M7,8V6A5,5 0 0,1 17,6V8H20V21H4V8H7M9,8H15V6A3,3 0 0,0 9,6V8Z",
        "clock" => "M12,2A10,10 0 1,0 22,12A10,10 0 0,0 12,2M12,20A8,8 0 1,1 20,12A8,8 0 0,1 12,20M12.5,7H11V13L16.2,16.1L17,14.8L12.5,12.2V7Z",
        "grid" => "M3,3H11V11H3V3M13,3H21V11H13V3M3,13H11V21H3V13M13,13H21V21H13V13Z",
        "console" => "M8,2H16A2,2 0 0,1 18,4V20A2,2 0 0,1 16,22H8A2,2 0 0,1 6,20V4A2,2 0 0,1 8,2M12,7A2,2 0 1,0 14,9A2,2 0 0,0 12,7Z",
        "hdd" => "M4,6H20A2,2 0 0,1 22,8V16A2,2 0 0,1 20,18H4A2,2 0 0,1 2,16V8A2,2 0 0,1 4,6M4,8V16H20V8H4M6,11H13V13H6V11M16.5,10.5A1.5,1.5 0 1,1 15,12A1.5,1.5 0 0,1 16.5,10.5Z",
        "power" => "M13,3H11V13H13V3M17.83,5.17L16.41,6.59A6.92,6.92 0 0,1 19,12A7,7 0 1,1 7.58,6.58L6.17,5.17A9,9 0 1,0 17.83,5.17Z",
        "gear" => "M19.4,13A7.6,7.6 0 0,0 19.5,12A7.6,7.6 0 0,0 19.4,11L21.5,9.4L19.5,5.9L17,6.9A7.4,7.4 0 0,0 15.3,5.9L14.9,3H10.9L10.5,5.9A7.4,7.4 0 0,0 8.8,6.9L6.3,5.9L4.3,9.4L6.4,11A7.6,7.6 0 0,0 6.4,13L4.3,14.6L6.3,18.1L8.8,17.1A7.4,7.4 0 0,0 10.5,18.1L10.9,21H14.9L15.3,18.1A7.4,7.4 0 0,0 17,17.1L19.5,18.1L21.5,14.6L19.4,13M12.9,15.2A3.2,3.2 0 1,1 16.1,12A3.2,3.2 0 0,1 12.9,15.2Z",
        "sliders" => "M3,6H21V8H3V6M3,11H21V13H3V11M3,16H21V18H3V16Z",
        "layout" => "M3,3H11V21H3V3M13,3H21V11H13V3M13,13H21V21H13V13Z",
        "wifi" => "M12,18A2,2 0 1,0 14,20A2,2 0 0,0 12,18M7.1,14.1L8.5,15.5A5,5 0 0,1 15.5,15.5L16.9,14.1A7,7 0 0,0 7.1,14.1M2.8,9.8L4.2,11.2A11,11 0 0,1 19.8,11.2L21.2,9.8A13,13 0 0,0 2.8,9.8Z",
        "globe" => "M12,2A10,10 0 1,0 22,12A10,10 0 0,0 12,2M4,12H20M12,4A14,14 0 0,1 15.5,12A14,14 0 0,1 12,20A14,14 0 0,1 8.5,12A14,14 0 0,1 12,4Z",
        "video" => "M4,5H15A2,2 0 0,1 17,7V10L22,6V18L17,14V17A2,2 0 0,1 15,19H4A2,2 0 0,1 2,17V7A2,2 0 0,1 4,5Z",
        "play" => "M7,5L19,12L7,19V5Z",
        "music" => "M12,3V13.55A4,4 0 1,0 14,17V7H18V3H12Z",
        "image" => "M4,4H20A2,2 0 0,1 22,6V18A2,2 0 0,1 20,20H4A2,2 0 0,1 2,18V6A2,2 0 0,1 4,4M5,17H19L15,12L12,15.5L10,13L5,17Z",
        "user" => "M12,4A4,4 0 1,1 8,8A4,4 0 0,1 12,4M4,20C4,16 7.6,13.5 12,13.5C16.4,13.5 20,16 20,20H4Z",
        "family" => "M9,5A3,3 0 1,1 6,8A3,3 0 0,1 9,5M16.5,7A2.3,2.3 0 1,1 14.2,9.3A2.3,2.3 0 0,1 16.5,7M3,19C3,16 5.7,14 9,14C12.3,14 15,16 15,19H3M15,19C15,17 16.5,15.4 18.5,15.4C20,15.4 21,16.6 21,19H15Z",
        "back" => "M20,11H7.8L13.4,5.4L12,4L4,12L12,20L13.4,18.6L7.8,13H20V11Z",
        "wrench" => "M21,6.5A5,5 0 0,1 14.5,11.3L7.2,18.6A2,2 0 1,1 4.4,15.8L11.7,8.5A5,5 0 0,1 16.5,2L13.9,4.6L16.4,7.1L19,4.5C19.8,5.1 20.5,5.7 21,6.5Z",
        "search" => "M9.5,3A6.5,6.5 0 0,1 16,9.5C16,11.1 15.4,12.6 14.4,13.7L20,19.3L18.6,20.7L13,15.1A6.5,6.5 0 1,1 9.5,3M9.5,5A4.5,4.5 0 1,0 14,9.5A4.5,4.5 0 0,0 9.5,5Z",
        "tv" => "M3,5H21A2,2 0 0,1 23,7V16A2,2 0 0,1 21,18H3A2,2 0 0,1 1,16V7A2,2 0 0,1 3,5M8,20H16V22H8V20Z",
        "star" => "M12,2.5L14.9,8.5L21.5,9.4L16.7,14L17.8,20.5L12,17.4L6.2,20.5L7.3,14L2.5,9.4L9.1,8.5L12,2.5Z",
        "lock" => "M12,3A4,4 0 0,1 16,7V10H18A1,1 0 0,1 19,11V20A1,1 0 0,1 18,21H6A1,1 0 0,1 5,20V11A1,1 0 0,1 6,10H8V7A4,4 0 0,1 12,3M12,5A2,2 0 0,0 10,7V10H14V7A2,2 0 0,0 12,5Z",
        "shield" => "M12,2L4,5V11C4,16.5 7.4,21.6 12,23C16.6,21.6 20,16.5 20,11V5L12,2Z",
        "plus" => "M11,5H13V11H19V13H13V19H11V13H5V11H11V5Z",
        "close" => "M6,6L12,12L18,6L19.4,7.4L13.4,13.4L19.4,19.4L18,20.8L12,14.8L6,20.8L4.6,19.4L10.6,13.4L4.6,7.4L6,6Z",
        "pin" => "M14,3L21,10L19,12L16.5,11.2L12.3,15.4L12.8,19L10.8,21L7.3,17.5L3.5,21.3L2.7,20.5L6.5,16.7L3,13.2L5,11.2L8.6,11.7L12.8,7.5L12,5L14,3Z",
        "chat" => "M4,4H20A2,2 0 0,1 22,6V16A2,2 0 0,1 20,18H8L4,22V6A2,2 0 0,1 4,4Z",
        "list" => "M4,6H20V8H4V6M4,11H20V13H4V11M4,16H14V18H4V16Z",
        "edit" => "M3,17.3V21H6.7L17.8,9.9L14.1,6.2L3,17.3M20.7,7A1,1 0 0,0 20.7,5.6L18.4,3.3A1,1 0 0,0 17,3.3L15.2,5.1L18.9,8.8L20.7,7Z",
        "help" => "M12,2A10,10 0 1,0 22,12A10,10 0 0,0 12,2M11,16H13V18H11V16M12,6A3.5,3.5 0 0,1 15.5,9.5C15.5,11.5 13.5,12.2 13,13H11C11.3,11.6 13.5,10.9 13.5,9.5A1.5,1.5 0 1,0 10.5,9.5H8.5A3.5,3.5 0 0,1 12,6Z",
        "alert" => "M12,3L2,20H22L12,3M11,10H13V14H11V10M11,16H13V18H11V16Z",
        "gift" => "M3,8H21V12H3V8M4,13H20V21H4V13Z",
        "sensor" => "M2,9H22V15H2V9M8,11A1,1 0 1,0 9,12A1,1 0 0,0 8,11M12,10.5A1.5,1.5 0 1,0 13.5,12A1.5,1.5 0 0,0 12,10.5M16,11A1,1 0 1,0 17,12A1,1 0 0,0 16,11Z",
        "pc" => "M3,4H21V16H3V4M2,18H22V20H2V18Z",
        "spark" => "M12,2L14.2,8.8L21,11L14.2,13.2L12,20L9.8,13.2L3,11L9.8,8.8L12,2Z",
        "ban" => "M12,2A10,10 0 1,0 22,12A10,10 0 0,0 12,2M4.9,6.3L17.7,19.1A8,8 0 0,1 4.9,6.3M19.1,17.7L6.3,4.9A8,8 0 0,1 19.1,17.7Z",
        _ => "M3,3H11V11H3V3M13,3H21V11H13V3M3,13H11V21H3V13M13,13H21V21H13V13Z",
    };

    public static readonly IReadOnlyList<ActionPresetDef> Actions = new List<ActionPresetDef>
    {
        new("disc", "Диск в приводе (DiscInTray)", true, "slot://DiscInTray", "", "", "", "common://ico_64x_installedgame.png", "Диск в приводе", "DiscInTray", false),
        new("games", "Мои игры (системные)", false, "", "EcNavToURI", "gameslibrary:_RootTitle=%slot_description%;", "", "common://ico_64x_controller.png", "Мои игры", "My Games", false),
        new("mygames", "Мои игры+ (с обложками)", false, "", "EcNavToLocalEpixManifest", "epix://metro360_mygames.xml", "", "common://ico_64x_games.png", "Мои игры+", "My Games+", false),
        new("myapps", "Приложения+ (с обложками)", false, "", "EcNavToLocalEpixManifest", "epix://metro360_myapps.xml", "", "common://ico_64x_Apps.png", "Приложения+", "My Apps+", false),
        new("recent", "Недавние (Quickplay)", false, "", "EcNavToURI", "contentlibrary:_SlotCount=10;SortOrder=2;_Launch=true;_Quickplay", "", "common://ico_64x_clock.png", "Недавние", "Recent", false),
        new("apps", "Мои приложения", false, "", "EcNavToURI", "applibrary:_LibraryType=apps;", "", "common://ico_64x_Apps.png", "Приложения", "Apps", false),
        new("store", "Магазин Metro360", false, "", "EcNavToLocalEpixManifest", "epix://metro360_store.xml", "", "common://ico_64x_Marketplace.png", "Магазин", "Store", false),
        new("layouts", "Макет дашборда (Переключатель)", false, "", "EcNavToLocalEpixManifest", "epix://metro360_layouts.xml", "", "common://ico_64x_changeTheme.png", "Макет дашборда", "Layouts", false),
        new("editor", "Редактор макета (на консоли)", false, "", "EcLaunchLocalTitle", @"hdd1:\Plugins\metro360\editor\MetroLayoutEditor.xex", "", "common://ico_64x_addEditText.png", "Редактор макета", "LayoutEditor", false),
        new("system", "Системные настройки", false, "", "EcNavToSettings", "", "", "common://ico_64x_console.png", "Система", "System", true),
        new("storage", "Хранилище (Memory.xzp)", false, "", "EcNavToSceneInApp", "Memory.xzp", "DeviceSelector.xur", "common://ico_64x_AllDevices.png", "Хранилище", "Storage", true),
        new("network", "Сеть (Network.xzp)", false, "", "EcNavToSceneInApp", "Network.xzp", "NetworkMain.xur", "common://ico_64x_network.png", "Сеть", "Network", true),
        new("profile", "Профиль", false, "", "EcShowGamerCard", "", "", "common://ico_64x_pic.png", "Профиль", "Profile", true),
        new("prefs", "Предпочтения", false, "", "EcShowOptionsUI", "", "", "common://ico_64x_SettingsPreferences.png", "Предпочтения", "Preferences", true),
        new("family", "Семейные настройки", false, "", "EcNavToFamilySettings", "", "", "common://ico_64x_family.png", "Семейные настройки", "Family", true),
        new("video", "Видео", false, "", "EcNavToVideoLibrary", "", "", "common://ico_64x_video.png", "Видео", "Video", false),
        new("music", "Музыка", false, "", "EcNavToMusicLibrary", "", "", "common://ico_64x_SongFile.png", "Музыка", "Music", false),
        new("pictures", "Изображения", false, "", "EcNavToPictureLibrary", "", "", "common://ico_64x_pic.png", "Изображения", "Pictures", false),
        new("xex", "Запуск .xex программы", false, "", "EcLaunchLocalTitle", @"hdd1:\Utils\Omni360.xex", "", "common://ico_64x_Manage.png", "Программа", "LaunchXex", false),
        new("reload", "Перезагрузить дашборд (@reload)", false, "", "EcLaunchLocalTitle", "@reload", "", "common://ico_64x_changeTheme.png", "Обновить даш", "ReloadDash", false),
        new("reboot", "Перезагрузка консоли (@reboot)", false, "", "EcLaunchLocalTitle", "@reboot", "", "common://ico_64x_Setting.png", "Перезагрузка", "Reboot", false),
        new("shutdown", "Выключить консоль", false, "", "EcShutdownConsole", "", "", "common://ico_64x_TurnOff.png", "Выключить", "Turn Off", false),
        new("back", "Назад", false, "", "EcNavBack", "", "", "common://ico_64x_Back.png", "Назад", "Back", false),
        new("custom", "Своя команда EpixCmd", false, "", "EcNavToURI", "", "", "common://ico_64x_Question.png", "Плитка", "Custom", false),
    };

    public sealed record AccentSwatch(string Hex, string NameRu, string NameEn);

    public static readonly IReadOnlyList<AccentSwatch> AccentSwatches = new List<AccentSwatch>
    {
        new("107C10", "Зелёный Xbox", "Xbox Green"),
        new("0063B1", "Кобальт", "Cobalt Blue"),
        new("C42B1C", "Алый красный", "Crimson Red"),
        new("744DA9", "Фиолетовый", "Royal Purple"),
        new("D83B01", "Оранжевый", "Sunset Orange"),
        new("008272", "Бирюзовый", "Emerald Teal"),
        new("C239B3", "Розовый", "Neon Magenta"),
        new("C19C00", "Золото", "Amber Gold"),
        new("464EB8", "Индиго", "Midnight Indigo"),
        new("525C68", "Графит", "Graphite Slate"),
    };

    public static string NormalizeHex(string? raw, string fallback = "107C10")
    {
        if (string.IsNullOrWhiteSpace(raw)) return fallback;
        var s = raw.Trim();
        if (s.StartsWith('#')) s = s[1..];
        if (s.Length != 6) return fallback;
        foreach (var ch in s)
        {
            bool ok = (ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'F') || (ch >= 'a' && ch <= 'f');
            if (!ok) return fallback;
        }
        return s.ToUpperInvariant();
    }

    public static bool TryParseHex(string? raw, out string hex)
    {
        hex = "107C10";
        if (string.IsNullOrWhiteSpace(raw)) return false;
        var s = raw.Trim();
        if (s.StartsWith('#')) s = s[1..];
        if (s.Length != 6) return false;
        foreach (var ch in s)
        {
            bool ok = (ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'F') || (ch >= 'a' && ch <= 'f');
            if (!ok) return false;
        }
        hex = s.ToUpperInvariant();
        return true;
    }

    public readonly record struct AccentDerived(
        byte R, byte G, byte B,
        byte DarkR, byte DarkG, byte DarkB,
        byte HeroR, byte HeroG, byte HeroB,
        byte FocusTopR, byte FocusTopG, byte FocusTopB,
        byte FocusMidR, byte FocusMidG, byte FocusMidB,
        byte SheenR, byte SheenG, byte SheenB,
        byte BadgeR, byte BadgeG, byte BadgeB);

    public static AccentDerived DeriveTileColors(string? rawHex)
    {
        var hex = NormalizeHex(rawHex);
        byte r = Convert.ToByte(hex[0..2], 16);
        byte g = Convert.ToByte(hex[2..4], 16);
        byte b = Convert.ToByte(hex[4..6], 16);
        static byte Clamp(int v) => (byte)Math.Clamp(v, 0, 255);

        return new AccentDerived(
            r, g, b,
            Clamp(r * 86 / 100), Clamp(g * 86 / 100), Clamp(b * 86 / 100),
            Clamp(r + 10), Clamp(g + 10), Clamp(b + 10),
            Clamp(r + (255 - r) * 32 / 100), Clamp(g + (255 - g) * 32 / 100), Clamp(b + (255 - b) * 32 / 100),
            Clamp(r + (255 - r) * 14 / 100), Clamp(g + (255 - g) * 14 / 100), Clamp(b + (255 - b) * 14 / 100),
            Clamp(r + (255 - r) * 65 / 100), Clamp(g + (255 - g) * 65 / 100), Clamp(b + (255 - b) * 65 / 100),
            Clamp(r + (255 - r) * 42 / 100), Clamp(g + (255 - g) * 42 / 100), Clamp(b + (255 - b) * 42 / 100));
    }
}
