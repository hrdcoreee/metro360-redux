using System;
using System.Collections.Generic;
using System.Linq;
using System.Text.RegularExpressions;
using System.Xml.Linq;
using Metro360Studio.Models;

namespace Metro360Studio.Services;

public static class LayoutXmlCodec
{
    private static string ElText(XElement? parent, string tag, string fallback = "")
        => parent?.Element(tag)?.Value.Trim() ?? fallback;

    public static DashManifest ParseDashHomeXml(string xml)
    {
        var doc = XDocument.Parse(xml.TrimStart('\uFEFF').Trim());
        var root = doc.Root ?? throw new InvalidOperationException("Пустой XML-манифест");
        var manifest = new DashManifest
        {
            Id = ElText(root, "id", "nuihub"),
            DefaultChannelId = ElText(root, "defaultchannelid", "HOME"),
        };

        foreach (var chEl in root.Elements("channel"))
        {
            var cdef = chEl.Element("channeldef");
            if (cdef == null) continue;

            var vuiCtx = "";
            var meta = chEl.Element("metadata");
            if (meta != null)
            {
                foreach (var prop in meta.Elements("property"))
                {
                    if (ElText(prop, "name") == "VuiContext")
                        vuiCtx = ElText(prop, "value");
                }
            }

            var ch = new DashChannel
            {
                Id = ElText(chEl, "id", "CHANNEL"),
                Description = ElText(cdef, "description", ElText(chEl, "id", "CHANNEL")),
                Template = cdef.Attribute("layouttemplate")?.Value ?? "epix://template6hd.xur",
                VuiContext = vuiCtx,
            };

            foreach (var sg in cdef.Elements("slotgroup"))
            {
                var sl = sg.Element("slot");
                if (sl == null) continue;

                var defPath = ElText(sl, "definitionpath");
                if (!string.IsNullOrEmpty(defPath))
                {
                    ch.Slots.Add(new DashSlot
                    {
                        Name = defPath.Contains("DiscInTray", StringComparison.OrdinalIgnoreCase) ? "DiscInTray" : "Slot",
                        Description = defPath.Contains("DiscInTray", StringComparison.OrdinalIgnoreCase) ? "Диск в приводе" : defPath,
                        Icon = "common://ico_64x_installedgame.png",
                        DefinitionPath = defPath,
                        Enabled = true,
                    });
                    continue;
                }

                var enabled = true;
                var smeta = sl.Element("metadata");
                if (smeta != null)
                {
                    foreach (var prop in smeta.Elements("property"))
                    {
                        if (ElText(prop, "name").Equals("enabled", StringComparison.OrdinalIgnoreCase) &&
                            ElText(prop, "value").Equals("no", StringComparison.OrdinalIgnoreCase))
                        {
                            enabled = false;
                        }
                    }
                }

                var onclick = sl.Element("onclick");
                ch.Slots.Add(new DashSlot
                {
                    Name = ElText(sl, "name", "Tile"),
                    Description = ElText(sl, "description", ElText(sl, "name", "Tile")),
                    Icon = ElText(sl.Element("deepasset"), "param", ""),
                    ShallowImg = ElText(sl, "shallowimg", ""),
                    Cmd = ElText(onclick, "cmd", ""),
                    Param = ElText(onclick, "param", ""),
                    Param2 = ElText(onclick, "param2", ""),
                    ControllerRequired = (sl.Attribute("showcontrollerrequired")?.Value ?? "").Equals("Yes", StringComparison.OrdinalIgnoreCase),
                    Enabled = enabled,
                });
            }

            manifest.Channels.Add(ch);
        }

        return manifest;
    }

    public static string BuildDashHomeXml(DashManifest model)
    {
        var defaultCh = !string.IsNullOrWhiteSpace(model.DefaultChannelId)
            ? model.DefaultChannelId.Trim()
            : model.Channels.FirstOrDefault()?.Id ?? "HOME";

        var root = new XElement("manifest",
            new XElement("id", string.IsNullOrWhiteSpace(model.Id) ? "nuihub" : model.Id.Trim()),
            new XElement("defaultchannelid", defaultCh));

        foreach (var ch in model.Channels)
        {
            var tpl = Catalog.GetTemplate(ch.Template);
            var chEl = new XElement("channel", new XElement("id", string.IsNullOrWhiteSpace(ch.Id) ? "TAB" : ch.Id.Trim()));

            if (!string.IsNullOrWhiteSpace(ch.VuiContext))
            {
                chEl.Add(new XElement("metadata",
                    new XElement("property",
                        new XElement("name", "VuiContext"),
                        new XElement("value", ch.VuiContext.Trim()))));
            }

            var cdef = new XElement("channeldef",
                new XAttribute("layouttemplate", tpl.Uri),
                new XElement("description", string.IsNullOrWhiteSpace(ch.Description) ? ch.Id : ch.Description.Trim()));

            foreach (var slot in ch.Slots.Take(tpl.Slots.Count))
            {
                if (slot.IsDefinitionSlot)
                {
                    cdef.Add(new XElement("slotgroup",
                        new XElement("slot",
                            new XElement("definitionpath", slot.DefinitionPath.Trim()))));
                    continue;
                }

                var slEl = new XElement("slot");
                if (slot.ControllerRequired)
                    slEl.Add(new XAttribute("showcontrollerrequired", "Yes"));

                var name = string.IsNullOrWhiteSpace(slot.Name) ? "Tile" : slot.Name.Trim();
                var desc = string.IsNullOrWhiteSpace(slot.Description) ? name : slot.Description.Trim();
                slEl.Add(new XElement("name", name));
                slEl.Add(new XElement("description", desc));

                if (!slot.Enabled)
                {
                    slEl.Add(new XElement("metadata",
                        new XElement("property",
                            new XElement("name", "enabled"),
                            new XElement("value", "no"))));
                }

                if (!string.IsNullOrWhiteSpace(slot.ShallowImg))
                {
                    slEl.Add(new XElement("shallowimg", slot.ShallowImg.Trim()));
                }
                else if (!string.IsNullOrWhiteSpace(slot.Icon))
                {
                    slEl.Add(new XElement("deepasset",
                        new XElement("format", "EpixScene"),
                        new XElement("path", "EsLiveTile"),
                        new XElement("param", slot.Icon.Trim())));
                }

                if (!string.IsNullOrWhiteSpace(slot.Cmd) && slot.Enabled)
                {
                    var onClick = new XElement("onclick",
                        new XElement("button", "A"),
                        new XElement("action", "EpixCmd"),
                        new XElement("cmd", slot.Cmd.Trim()));
                    if (!string.IsNullOrWhiteSpace(slot.Param))
                        onClick.Add(new XElement("param", slot.Param.Trim()));
                    if (!string.IsNullOrWhiteSpace(slot.Param2))
                        onClick.Add(new XElement("param2", slot.Param2.Trim()));
                    slEl.Add(onClick);
                }

                cdef.Add(new XElement("slotgroup", slEl));
            }

            chEl.Add(cdef);
            root.Add(chEl);
        }

        var doc = new XDocument(new XDeclaration("1.0", "utf-8", null), root);
        return doc.Declaration + "\n" + doc.Root + "\n";
    }

    public static string BuildLayoutsManifestXml(IReadOnlyList<PresetEntry> presets, AppLang lang = AppLang.Ru)
    {
        var model = new DashManifest
        {
            Id = "metro360layouts",
            DefaultChannelId = "LAYOUTS",
        };

        const int chunkSize = 6;
        int pageCount = Math.Max(1, (int)Math.Ceiling(presets.Count / (double)chunkSize));
        for (int p = 0; p < pageCount; p++)
        {
            var ch = new DashChannel
            {
                Id = p == 0 ? "LAYOUTS" : $"LAYOUTS_{p + 1}",
                Description = p == 0 ? (lang == AppLang.Ru ? "Макеты" : "Layouts") : (lang == AppLang.Ru ? $"Макеты {p + 1}" : $"Layouts {p + 1}"),
                Template = "epix://template6hd.xur",
            };
            ch.Slots.Add(new DashSlot
            {
                Name = "Back",
                Description = lang == AppLang.Ru ? "Назад" : "Back",
                Icon = "common://ico_64x_Back.png",
                Cmd = "EcNavBack",
                Enabled = true,
            });
            ch.Slots.Add(new DashSlot
            {
                Name = "LayoutEditor",
                Description = lang == AppLang.Ru ? "Редактор макета" : "Layout Editor",
                Icon = "common://ico_64x_addEditText.png",
                Cmd = "EcLaunchLocalTitle",
                Param = @"hdd1:\Plugins\metro360\editor\MetroLayoutEditor.xex",
                Enabled = true,
            });

            foreach (var entry in presets.Skip(p * chunkSize).Take(chunkSize))
            {
                var fname = string.IsNullOrWhiteSpace(entry.File) ? $"{entry.Id}.xml" : entry.File;
                var jname = string.IsNullOrWhiteSpace(entry.Preview) ? $"{entry.Id}.jpg" : entry.Preview;
                var title = string.IsNullOrWhiteSpace(entry.Title) ? entry.Id : entry.Title;
                if (lang == AppLang.En) title = Catalog.TranslateToEnglish(title);
                ch.Slots.Add(new DashSlot
                {
                    Name = entry.Id,
                    Description = title,
                    Icon = "",
                    ShallowImg = $"epix://metro360_previews/{jname}",
                    Cmd = "EcLaunchLocalTitle",
                    Param = $"@layout:{fname}",
                    Enabled = true,
                });
            }

            model.Channels.Add(ch);
        }

        return BuildDashHomeXml(model);
    }

    public static string BuildLibraryHubXml(string kind, IReadOnlyList<LibraryItem> items, AppLang lang = AppLang.Ru)
    {
        bool isGames = !string.Equals(kind, "app", StringComparison.OrdinalIgnoreCase);
        var model = new DashManifest
        {
            Id = isGames ? "metro360mygames" : "metro360myapps",
            DefaultChannelId = "PAGE1",
        };

        // Page 1 reserves 2 utility slots (Back + Stock Library / Layout Editor), leaving 6 items on page 1 and 8 on later pages.
        var remaining = items.ToList();
        int pageIdx = 1;
        do
        {
            var ch = new DashChannel
            {
                Id = $"PAGE{pageIdx}",
                Description = isGames
                    ? (pageIdx == 1 ? (lang == AppLang.Ru ? "мои игры" : "my games") : (lang == AppLang.Ru ? $"игры {pageIdx}" : $"games {pageIdx}"))
                    : (pageIdx == 1 ? (lang == AppLang.Ru ? "приложения" : "apps") : (lang == AppLang.Ru ? $"приложения {pageIdx}" : $"apps {pageIdx}")),
                Template = "epix://template6hd.xur",
                VuiContext = isGames ? "game" : "",
            };

            if (pageIdx == 1)
            {
                ch.Slots.Add(new DashSlot
                {
                    Name = "Back",
                    Description = lang == AppLang.Ru ? "Назад" : "Back",
                    Icon = "common://ico_64x_Back.png",
                    Cmd = "EcNavBack",
                    Enabled = true,
                });
                if (isGames)
                {
                    ch.Slots.Add(new DashSlot
                    {
                        Name = "StockLibrary",
                        Description = lang == AppLang.Ru ? "Системная библиотека" : "Stock Library",
                        Icon = "common://ico_64x_controller.png",
                        Cmd = "EcNavToURI",
                        Param = "gameslibrary:_RootTitle=%slot_description%;",
                        Enabled = true,
                    });
                }
                else
                {
                    ch.Slots.Add(new DashSlot
                    {
                        Name = "LayoutEditor",
                        Description = lang == AppLang.Ru ? "Редактор макета" : "Layout Editor",
                        Icon = "common://ico_64x_addEditText.png",
                        Cmd = "EcLaunchLocalTitle",
                        Param = @"hdd1:\Plugins\metro360\editor\MetroLayoutEditor.xex",
                        Enabled = true,
                    });
                }
            }

            int take = pageIdx == 1 ? 6 : 8;
            foreach (var it in remaining.Take(take))
            {
                var safeName = string.IsNullOrWhiteSpace(it.Id) ? SanitizePresetId(it.Title) : it.Id;
                var desc = string.IsNullOrWhiteSpace(it.Title) ? safeName : it.Title;
                ch.Slots.Add(new DashSlot
                {
                    Name = safeName,
                    Description = desc,
                    Icon = string.IsNullOrWhiteSpace(it.IconPath)
                        ? (isGames ? "common://ico_64x_controller.png" : "common://ico_64x_Apps.png")
                        : it.IconPath,
                    ShallowImg = string.IsNullOrWhiteSpace(it.CoverFile) ? "" : $"epix://metro360_covers/{it.CoverFile}",
                    Cmd = "EcLaunchLocalTitle",
                    Param = it.LaunchPath,
                    Enabled = !string.IsNullOrWhiteSpace(it.LaunchPath),
                });
            }

            remaining = remaining.Skip(take).ToList();
            model.Channels.Add(ch);
            pageIdx++;
        } while (remaining.Count > 0 && pageIdx <= 10);

        return BuildDashHomeXml(model);
    }

    public static string SanitizePresetId(string raw)
    {
        var s = Regex.Replace((raw ?? "").Trim().ToLowerInvariant(), @"[^a-z0-9_-]+", "_").Trim('_');
        if (s.Length > 40) s = s[..40];
        return string.IsNullOrEmpty(s) ? "custom_layout" : s;
    }
}
