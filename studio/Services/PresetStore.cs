using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.Json;
using Metro360Studio.Models;

namespace Metro360Studio.Services;

public sealed class PresetStore
{
    public string LayoutsDir { get; }
    public string PreviewsDir { get; }
    public string IndexPath { get; }
    public string LayoutsManifestPath { get; }
    public string LayoutsManifestEnPath { get; }
    public string ActiveDashHomePath { get; }
    public string AccentConfigPath { get; }
    public string CoversDir { get; }
    public string LibraryJsonPath { get; }
    public string MyGamesXmlPath { get; }
    public string MyGamesEnXmlPath { get; }
    public string MyAppsXmlPath { get; }
    public string MyAppsEnXmlPath { get; }

    public PresetStore()
    {
        var repoAssets = FindRepoAssetsDir();
        if (repoAssets != null)
        {
            LayoutsDir = Path.Combine(repoAssets, "layouts");
            PreviewsDir = Path.Combine(repoAssets, "previews");
            CoversDir = Path.Combine(repoAssets, "covers");
            LayoutsManifestPath = Path.Combine(repoAssets, "layouts.xml");
            LayoutsManifestEnPath = Path.Combine(repoAssets, "layouts_en.xml");
            ActiveDashHomePath = Path.Combine(repoAssets, "dashhome.xml");
            AccentConfigPath = Path.Combine(repoAssets, "accent.txt");
            LibraryJsonPath = Path.Combine(repoAssets, "library.json");
            MyGamesXmlPath = Path.Combine(repoAssets, "mygames.xml");
            MyGamesEnXmlPath = Path.Combine(repoAssets, "mygames_en.xml");
            MyAppsXmlPath = Path.Combine(repoAssets, "myapps.xml");
            MyAppsEnXmlPath = Path.Combine(repoAssets, "myapps_en.xml");
        }
        else
        {
            var baseDir = Path.Combine(AppContext.BaseDirectory, "presets");
            LayoutsDir = Path.Combine(baseDir, "layouts");
            PreviewsDir = Path.Combine(baseDir, "previews");
            CoversDir = Path.Combine(baseDir, "covers");
            LayoutsManifestPath = Path.Combine(baseDir, "layouts.xml");
            LayoutsManifestEnPath = Path.Combine(baseDir, "layouts_en.xml");
            ActiveDashHomePath = Path.Combine(baseDir, "dashhome.xml");
            AccentConfigPath = Path.Combine(baseDir, "accent.txt");
            LibraryJsonPath = Path.Combine(baseDir, "library.json");
            MyGamesXmlPath = Path.Combine(baseDir, "mygames.xml");
            MyGamesEnXmlPath = Path.Combine(baseDir, "mygames_en.xml");
            MyAppsXmlPath = Path.Combine(baseDir, "myapps.xml");
            MyAppsEnXmlPath = Path.Combine(baseDir, "myapps_en.xml");
        }
        IndexPath = Path.Combine(LayoutsDir, "presets.json");

        Directory.CreateDirectory(LayoutsDir);
        Directory.CreateDirectory(PreviewsDir);
        Directory.CreateDirectory(CoversDir);
        EnsureSeededIfEmpty();
    }

    private static string? FindRepoAssetsDir()
    {
        var dir = new DirectoryInfo(AppContext.BaseDirectory);
        for (int i = 0; i < 8 && dir != null; i++)
        {
            var candidate = Path.Combine(dir.FullName, "plugin", "assets");
            if (Directory.Exists(candidate) && File.Exists(Path.Combine(candidate, "layouts", "presets.json")))
                return candidate;
            dir = dir.Parent;
        }
        dir = new DirectoryInfo(Environment.CurrentDirectory);
        for (int i = 0; i < 5 && dir != null; i++)
        {
            var candidate = Path.Combine(dir.FullName, "plugin", "assets");
            if (Directory.Exists(candidate) && File.Exists(Path.Combine(candidate, "layouts", "presets.json")))
                return candidate;
            dir = dir.Parent;
        }
        return null;
    }

    public List<PresetEntry> LoadIndex()
    {
        if (!File.Exists(IndexPath)) return new();
        var json = File.ReadAllText(IndexPath);
        return JsonSerializer.Deserialize<List<PresetEntry>>(json, new JsonSerializerOptions
        {
            PropertyNameCaseInsensitive = true
        }) ?? new();
    }

    public void SaveIndex(IReadOnlyList<PresetEntry> entries)
    {
        var json = JsonSerializer.Serialize(entries, new JsonSerializerOptions
        {
            WriteIndented = true,
            PropertyNamingPolicy = JsonNamingPolicy.CamelCase,
        });
        File.WriteAllText(IndexPath, json);
    }

    public DashManifest LoadPresetModel(string id)
    {
        var entry = LoadIndex().FirstOrDefault(p => p.Id == id);
        var fname = entry?.File ?? $"{id}.xml";
        var path = Path.Combine(LayoutsDir, fname);
        if (!File.Exists(path))
            throw new FileNotFoundException($"Пресет не найден: {path}");
        return LayoutXmlCodec.ParseDashHomeXml(File.ReadAllText(path));
    }

    public byte[] LoadPreviewBytes(PresetEntry entry)
    {
        var path = Path.Combine(PreviewsDir, string.IsNullOrEmpty(entry.Preview) ? $"{entry.Id}.jpg" : entry.Preview);
        if (File.Exists(path)) return File.ReadAllBytes(path);
        var model = LoadPresetModel(entry.Id);
        return PreviewRenderer.RenderCardJpeg(model, entry.Title, entry.Subtitle);
    }

    public string LoadAccentHex()
    {
        try
        {
            if (File.Exists(AccentConfigPath))
                return Catalog.NormalizeHex(File.ReadAllText(AccentConfigPath));
        }
        catch { }
        return "107C10";
    }

    public void SaveAccentHex(string hex)
    {
        try { File.WriteAllText(AccentConfigPath, Catalog.NormalizeHex(hex)); } catch { }
    }

    public LibraryCollection LoadLibrary()
    {
        try
        {
            if (File.Exists(LibraryJsonPath))
            {
                var json = File.ReadAllText(LibraryJsonPath);
                return JsonSerializer.Deserialize<LibraryCollection>(json, new JsonSerializerOptions
                {
                    PropertyNameCaseInsensitive = true
                }) ?? new LibraryCollection();
            }
        }
        catch { }
        return new LibraryCollection();
    }

    public void SaveLibrary(LibraryCollection lib)
    {
        var json = JsonSerializer.Serialize(lib, new JsonSerializerOptions
        {
            WriteIndented = true,
            PropertyNamingPolicy = JsonNamingPolicy.CamelCase,
        });
        File.WriteAllText(LibraryJsonPath, json);
        File.WriteAllText(MyGamesXmlPath, LayoutXmlCodec.BuildLibraryHubXml("game", lib.Games, AppLang.Ru));
        File.WriteAllText(MyGamesEnXmlPath, LayoutXmlCodec.BuildLibraryHubXml("game", lib.Games, AppLang.En));
        File.WriteAllText(MyAppsXmlPath, LayoutXmlCodec.BuildLibraryHubXml("app", lib.Apps, AppLang.Ru));
        File.WriteAllText(MyAppsEnXmlPath, LayoutXmlCodec.BuildLibraryHubXml("app", lib.Apps, AppLang.En));
    }

    public string SaveCoverBytes(string itemId, byte[] jpegBytes)
    {
        Directory.CreateDirectory(CoversDir);
        var fileName = $"{LayoutXmlCodec.SanitizePresetId(itemId)}.jpg";
        File.WriteAllBytes(Path.Combine(CoversDir, fileName), jpegBytes);
        return fileName;
    }

    public byte[]? LoadCoverBytes(string? coverFile)
    {
        if (string.IsNullOrWhiteSpace(coverFile)) return null;
        var path = Path.Combine(CoversDir, coverFile);
        return File.Exists(path) ? File.ReadAllBytes(path) : null;
    }

    public PresetEntry SavePreset(string rawId, string title, string subtitle, DashManifest model, bool alsoWriteActive = false)
    {
        var id = LayoutXmlCodec.SanitizePresetId(rawId);
        var xmlName = $"{id}.xml";
        var jpgName = $"{id}.jpg";

        var accent = LoadAccentHex();
        var xml = LayoutXmlCodec.BuildDashHomeXml(model);
        var jpgRu = PreviewRenderer.RenderCardJpeg(model, title, subtitle, 512, 92, AppLang.Ru, accent);
        var jpgEn = PreviewRenderer.RenderCardJpeg(model, title, subtitle, 512, 92, AppLang.En, accent);

        File.WriteAllText(Path.Combine(LayoutsDir, xmlName), xml);
        File.WriteAllBytes(Path.Combine(PreviewsDir, jpgName), jpgRu);
        File.WriteAllBytes(Path.Combine(PreviewsDir, $"{id}_en.jpg"), jpgEn);

        var list = LoadIndex();
        var existing = list.FirstOrDefault(p => p.Id == id);
        var entry = new PresetEntry
        {
            Id = id,
            Title = string.IsNullOrWhiteSpace(title) ? id : title.Trim(),
            Subtitle = (subtitle ?? "").Trim(),
            File = xmlName,
            Preview = jpgName,
            Builtin = existing?.Builtin ?? false,
        };
        if (existing != null) list[list.IndexOf(existing)] = entry;
        else list.Add(entry);
        SaveIndex(list);

        File.WriteAllText(LayoutsManifestPath, LayoutXmlCodec.BuildLayoutsManifestXml(list, AppLang.Ru));
        File.WriteAllText(LayoutsManifestEnPath, LayoutXmlCodec.BuildLayoutsManifestXml(list, AppLang.En));
        if (alsoWriteActive)
            File.WriteAllText(ActiveDashHomePath, xml);

        return entry;
    }

    public void DeletePreset(string id)
    {
        var list = LoadIndex();
        if (list.Count <= 1) throw new InvalidOperationException("Нельзя удалить последний пресет.");
        var target = list.FirstOrDefault(p => p.Id == id) ?? throw new InvalidOperationException("Пресет не найден.");
        list.Remove(target);
        SaveIndex(list);

        TryDelete(Path.Combine(LayoutsDir, target.File));
        TryDelete(Path.Combine(PreviewsDir, target.Preview));
        File.WriteAllText(LayoutsManifestPath, LayoutXmlCodec.BuildLayoutsManifestXml(list));
    }

    private static void TryDelete(string path)
    {
        try { if (File.Exists(path)) File.Delete(path); } catch { }
    }

    private void EnsureSeededIfEmpty()
    {
        if (LoadIndex().Count > 0) return;
        SavePreset("grid4x2", "Сетка 4×2", "Ровная сетка из 8 быстрых плиток", CreateDefaultModel("epix://template6hd.xur"), true);
        SavePreset("classic_metro", "Классика Metro", "Большой центр и 8 плиток вокруг", CreateDefaultModel("epix://Template1HD.xur"));
        SavePreset("hero_center", "Герой по центру", "Крупный квадрат в центре + 5 плиток", CreateDefaultModel("epix://Template17HD.xur"));
        SavePreset("minimal_hero", "Минимализм", "Фокус на играх: 1 большой + 4 плитки", CreateDefaultModel("epix://Template16HD.xur"));
    }

    public static DashManifest CreateDefaultModel(string homeTemplate)
    {
        static DashSlot SlotFrom(string id)
        {
            var a = Catalog.Actions.First(x => x.Id == id);
            return new DashSlot
            {
                Name = a.DefaultName,
                Description = a.DefaultDesc,
                Icon = a.Icon,
                DefinitionPath = a.DefinitionPath,
                Cmd = a.Cmd,
                Param = a.Param,
                Param2 = a.Param2,
                ControllerRequired = a.ControllerRequired,
                Enabled = true,
            };
        }

        return new DashManifest
        {
            Id = "nuihub",
            DefaultChannelId = "HOME",
            Channels = new()
            {
                new DashChannel
                {
                    Id = "HOME",
                    Description = "домашняя",
                    Template = homeTemplate,
                    Slots = new() { SlotFrom("disc"), SlotFrom("games"), SlotFrom("recent"), SlotFrom("store"), SlotFrom("apps"), SlotFrom("storage"), SlotFrom("layouts"), SlotFrom("reboot") },
                },
                new DashChannel
                {
                    Id = "GAMES",
                    Description = "игры",
                    Template = "epix://template6hd.xur",
                    VuiContext = "game",
                    Slots = new() { SlotFrom("games"), SlotFrom("recent"), SlotFrom("store"), SlotFrom("disc") },
                },
                new DashChannel
                {
                    Id = "APPS",
                    Description = "приложения",
                    Template = "epix://template6hd.xur",
                    Slots = new() { SlotFrom("apps"), SlotFrom("video"), SlotFrom("music"), SlotFrom("pictures") },
                },
                new DashChannel
                {
                    Id = "SETTINGS",
                    Description = "настройки",
                    Template = "epix://template6hd.xur",
                    Slots = new() { SlotFrom("system"), SlotFrom("layouts"), SlotFrom("storage"), SlotFrom("network"), SlotFrom("profile"), SlotFrom("prefs"), SlotFrom("reboot"), SlotFrom("shutdown") },
                },
            }
        };
    }
}
