using System.Collections.Generic;

namespace Metro360Studio.Models;

public sealed class DashManifest
{
    public string Id { get; set; } = "nuihub";
    public string DefaultChannelId { get; set; } = "HOME";
    public List<DashChannel> Channels { get; set; } = new();
}

public sealed class DashChannel
{
    public string Id { get; set; } = "HOME";
    public string Description { get; set; } = "домашняя";
    public string Template { get; set; } = "epix://template6hd.xur";
    public string VuiContext { get; set; } = "";
    public string DefinitionPath { get; set; } = "";
    public List<DashSlot> Slots { get; set; } = new();

    public bool IsDefinitionChannel => !string.IsNullOrWhiteSpace(DefinitionPath);
}

public sealed class DashSlot
{
    public string Name { get; set; } = "Tile";
    public string Description { get; set; } = "Плитка";
    public string Icon { get; set; } = "common://ico_64x_Apps.png";
    public string ShallowImg { get; set; } = "";
    public string DefinitionPath { get; set; } = "";
    public string Cmd { get; set; } = "";
    public string Param { get; set; } = "";
    public string Param2 { get; set; } = "";
    public bool ControllerRequired { get; set; }
    public bool Enabled { get; set; } = true;

    public bool IsDefinitionSlot => !string.IsNullOrWhiteSpace(DefinitionPath);
}

public sealed record SlotRect(int Index, double X, double Y, double W, double H, bool Hero = false);

public sealed record TemplateDef(
    string Uri,
    string Key,
    string Name,
    string ShortLabel,
    string Description,
    double ContainerW,
    double ContainerH,
    IReadOnlyList<SlotRect> Slots);

public sealed record IconDef(string Path, string Label, string Category, string Glyph);

public sealed record ActionPresetDef(
    string Id,
    string Label,
    bool IsDefinition,
    string DefinitionPath,
    string Cmd,
    string Param,
    string Param2,
    string Icon,
    string DefaultDesc,
    string DefaultName,
    bool ControllerRequired);

public sealed class PresetEntry
{
    public string Id { get; set; } = "";
    public string Title { get; set; } = "";
    public string Subtitle { get; set; } = "";
    public string File { get; set; } = "";
    public string Preview { get; set; } = "";
    public bool Builtin { get; set; }
}

public sealed record DiscoveredConsole(
    string Host,
    int Port,
    string Version,
    string Build,
    string ActiveLayout,
    string Accent = "");

public sealed class LibraryItem
{
    public string Id { get; set; } = "";
    public string Kind { get; set; } = "game"; // "game" or "app"
    public string Title { get; set; } = "";
    public string LaunchPath { get; set; } = "";
    public string TitleId { get; set; } = "";
    public string CoverFile { get; set; } = "";
    public string IconPath { get; set; } = "common://ico_64x_controller.png";
    public string Description { get; set; } = "";
}

public sealed class LibraryCollection
{
    public List<LibraryItem> Games { get; set; } = new();
    public List<LibraryItem> Apps { get; set; } = new();
}

public sealed record CoverSearchResult(
    string Source,
    string Title,
    string TitleId,
    string ImageUrl,
    bool IsFullWraparound,
    string Subtitle);

public sealed record ScannedMediaEntry(
    string Kind,
    string TitleId,
    string Title,
    string LaunchPath);
