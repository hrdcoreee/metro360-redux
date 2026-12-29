using System;
using System.Linq;
using Metro360Studio.Models;
using SkiaSharp;

namespace Metro360Studio.Services;

public static class PreviewRenderer
{
    private static SKTypeface GetFont(bool bold)
    {
        var families = new[] { "Segoe UI", "DejaVu Sans", "Liberation Sans", "Arial" };
        foreach (var fam in families)
        {
            var style = bold ? SKFontStyle.Bold : SKFontStyle.Normal;
            var tf = SKTypeface.FromFamilyName(fam, style);
            if (tf != null) return tf;
        }
        return SKTypeface.Default;
    }

    private static string Truncate(string text, SKPaint paint, float maxWidth)
    {
        if (string.IsNullOrEmpty(text)) return "";
        if (paint.MeasureText(text) <= maxWidth) return text;
        var s = text;
        while (s.Length > 1 && paint.MeasureText(s + "…") > maxWidth)
            s = s[..^1];
        return s.TrimEnd() + "…";
    }

    public static byte[] RenderCardJpeg(DashManifest model, string title = "", string subtitle = "", int size = 512, int quality = 92, AppLang? langOverride = null, string accentHex = "107C10")
    {
        var lang = langOverride ?? Loc.Current;
        var pal = Catalog.DeriveTileColors(accentHex);
        var activeCh = model.Channels.FirstOrDefault(c =>
            c.Id.Equals(model.DefaultChannelId, StringComparison.OrdinalIgnoreCase))
            ?? model.Channels.FirstOrDefault()
            ?? new DashChannel { Id = "HOME", Description = "домашняя", Template = "epix://template6hd.xur" };

        var tpl = Catalog.GetTemplate(activeCh.Template);

        using var surface = SKSurface.Create(new SKImageInfo(size, size, SKColorType.Rgba8888, SKAlphaType.Opaque));
        var canvas = surface.Canvas;

        // Card vertical gradient background
        using (var bgPaint = new SKPaint())
        {
            bgPaint.Shader = SKShader.CreateLinearGradient(
                new SKPoint(0, 0), new SKPoint(0, size),
                new[] { new SKColor(34, 38, 43), new SKColor(20, 23, 27), new SKColor(12, 14, 17) },
                new[] { 0f, 0.72f, 1f },
                SKShaderTileMode.Clamp);
            canvas.DrawRect(0, 0, size, size, bgPaint);
        }

        // Top accent bar
        using (var accent = new SKPaint { Color = new SKColor(pal.R, pal.G, pal.B) })
            canvas.DrawRect(0, 0, size, 8, accent);

        var boldTf = GetFont(true);
        var regTf = GetFont(false);

        using var badgePaint = new SKPaint { Color = new SKColor(pal.BadgeR, pal.BadgeG, pal.BadgeB), TextSize = 20, IsAntialias = true, Typeface = boldTf };
        using var countPaint = new SKPaint { Color = new SKColor(195, 200, 206), TextSize = 20, IsAntialias = true, Typeface = boldTf };
        using var subPaint = new SKPaint { Color = new SKColor(160, 166, 174), TextSize = 17, IsAntialias = true, Typeface = regTf };

        var tplName = lang == AppLang.Ru ? tpl.Name : Catalog.TranslateToEnglish(tpl.Name);
        var tplShort = lang == AppLang.Ru ? tpl.ShortLabel : tpl.ShortLabel.Replace("пл.", "tiles");
        var badge = $"{tplShort}  •  {tplName}".ToUpperInvariant();
        canvas.DrawText(badge, 28, 44, badgePaint);

        var countText = $"{activeCh.Slots.Count}/{tpl.Slots.Count}";
        canvas.DrawText(countText, size - 28 - countPaint.MeasureText(countText), 44, countPaint);

        var subText = lang == AppLang.Ru ? subtitle : Catalog.TranslateToEnglish(subtitle);
        if (!string.IsNullOrWhiteSpace(subText))
            canvas.DrawText(Truncate(subText, subPaint, size - 56), 28, 72, subPaint);

        // 16:9 miniature screen
        float scrW = size - 56;
        float scrH = MathF.Round(scrW * 9f / 16f);
        float scrX = 28;
        float scrY = 94;

        using (var framePaint = new SKPaint { Color = new SKColor(72, 78, 86) })
            canvas.DrawRect(scrX - 2, scrY - 2, scrW + 4, scrH + 4, framePaint);

        canvas.Save();
        canvas.ClipRect(new SKRect(scrX, scrY, scrX + scrW, scrY + scrH));
        using (var scrBg = new SKPaint())
        {
            scrBg.Shader = SKShader.CreateLinearGradient(
                new SKPoint(scrX, scrY), new SKPoint(scrX, scrY + scrH),
                new[] { new SKColor(66, 70, 75), new SKColor(176, 180, 184), new SKColor(148, 152, 158) },
                new[] { 0f, 0.58f, 1f },
                SKShaderTileMode.Clamp);
            canvas.DrawRect(scrX, scrY, scrW, scrH, scrBg);
        }

        // Tabs strip
        using var tabActive = new SKPaint { Color = SKColors.White, TextSize = 16, IsAntialias = true, Typeface = boldTf };
        using var tabDim = new SKPaint { Color = new SKColor(208, 212, 216), TextSize = 15, IsAntialias = true, Typeface = regTf };
        float tx = scrX + 28;
        float ty = scrY + 34;
        foreach (var ch in model.Channels.Take(5))
        {
            var lbl = Catalog.ResolveDisplayText(string.IsNullOrWhiteSpace(ch.Description) ? ch.Id : ch.Description, lang);
            var p = ReferenceEquals(ch, activeCh) ? tabActive : tabDim;
            canvas.DrawText(lbl, tx, ty, p);
            tx += p.MeasureText(lbl) + 18;
            if (tx > scrX + scrW - 30) break;
        }

        // Tiles at exact XUR8 proportions
        float gridMaxW = scrW - 56;
        float gridMaxH = scrH - 92;
        float scale = Math.Min(gridMaxW / (float)tpl.ContainerW, gridMaxH / (float)tpl.ContainerH);
        float gw = (float)tpl.ContainerW * scale;
        float gh = (float)tpl.ContainerH * scale;
        float gx = scrX + (scrW - gw) / 2f;
        float gy = scrY + 50 + (gridMaxH - gh) / 2f;

        using var tilePaint = new SKPaint { IsAntialias = true };
        using var topLine = new SKPaint { StrokeWidth = 1, IsAntialias = true };
        using var glyphPaint = new SKPaint { Color = new SKColor(248, 252, 248), IsAntialias = true, Style = SKPaintStyle.Fill };
        using var labelPaint = new SKPaint { Color = new SKColor(246, 250, 246), IsAntialias = true, Typeface = boldTf };
        using var emptyOutline = new SKPaint { Color = new SKColor(175, 180, 185), Style = SKPaintStyle.Stroke, StrokeWidth = 1 };

        for (int i = 0; i < tpl.Slots.Count; i++)
        {
            var r = tpl.Slots[i];
            var rect = new SKRect(
                gx + (float)r.X * scale,
                gy + (float)r.Y * scale,
                gx + (float)(r.X + r.W) * scale,
                gy + (float)(r.Y + r.H) * scale);

            if (i < activeCh.Slots.Count)
            {
                var sl = activeCh.Slots[i];
                tilePaint.Color = !sl.Enabled
                    ? new SKColor(98, 108, 102)
                    : i == 0
                        ? new SKColor(pal.FocusMidR, pal.FocusMidG, pal.FocusMidB)
                        : r.Hero
                            ? new SKColor(pal.HeroR, pal.HeroG, pal.HeroB)
                            : new SKColor(pal.R, pal.G, pal.B);
                canvas.DrawRect(rect, tilePaint);
                topLine.Color = sl.Enabled ? new SKColor(pal.SheenR, pal.SheenG, pal.SheenB) : new SKColor(135, 140, 136);
                canvas.DrawLine(rect.Left, rect.Top, rect.Right, rect.Top, topLine);

                // Vector glyph from SVG path
                var pathStr = Catalog.SvgPathForGlyph(Catalog.GlyphForSlot(sl));
                using var skPath = SKPath.ParseSvgPathData(pathStr);
                if (skPath != null)
                {
                    float gSize = Math.Max(14f, Math.Min(rect.Width, rect.Height) * 0.44f);
                    float gScale = gSize / 24f;
                    canvas.Save();
                    float centerOffset = rect.Height >= 56 ? -7f : -4f;
                    canvas.Translate(rect.MidX - gSize / 2f, rect.MidY - gSize / 2f + centerOffset);
                    canvas.Scale(gScale, gScale);
                    canvas.DrawPath(skPath, glyphPaint);
                    canvas.Restore();
                }

                if (rect.Height >= 40)
                {
                    labelPaint.TextSize = rect.Width >= 95 ? 13.5f : 11.5f;
                    labelPaint.Typeface = rect.Width >= 140 ? boldTf : regTf;
                    var text = Catalog.ResolveDisplayText(string.IsNullOrWhiteSpace(sl.Description) ? sl.Name : sl.Description, lang);
                    canvas.DrawText(Truncate(text, labelPaint, rect.Width - 10), rect.Left + 6, rect.Bottom - 6, labelPaint);
                }
            }
            else
            {
                tilePaint.Color = new SKColor(120, 124, 128);
                canvas.DrawRect(rect, tilePaint);
                canvas.DrawRect(rect, emptyOutline);
            }
        }

        // Bottom "(A) Выбрать" indicator
        using (var aDot = new SKPaint { Color = new SKColor(52, 198, 42), IsAntialias = true })
            canvas.DrawCircle(scrX + 34, scrY + scrH - 14, 6.5f, aDot);
        using (var aTxt = new SKPaint { Color = new SKColor(238, 242, 244), TextSize = 12, IsAntialias = true, Typeface = regTf })
            canvas.DrawText(lang == AppLang.Ru ? "Выбрать" : "Select", scrX + 46, scrY + scrH - 10, aTxt);

        canvas.Restore();

        // Divider above clean dark bottom zone reserved for Xbox 360 caption overlay
        using (var div = new SKPaint { Color = new SKColor(54, 62, 70), StrokeWidth = 1 })
            canvas.DrawLine(28, 372, size - 28, 372, div);

        var summary = string.Join("  •  ", model.Channels.Take(4)
            .Select(c => Catalog.ResolveDisplayText(string.IsNullOrWhiteSpace(c.Description) ? c.Id : c.Description, lang).ToUpperInvariant()));
        using (var sumPaint = new SKPaint { Color = new SKColor(135, 143, 152), TextSize = 14, IsAntialias = true, Typeface = regTf })
            canvas.DrawText(Truncate(summary, sumPaint, size - 56), 28, 398, sumPaint);

        using var img = surface.Snapshot();
        using var data = img.Encode(SKEncodedImageFormat.Jpeg, quality);
        return data.ToArray();
    }
}
