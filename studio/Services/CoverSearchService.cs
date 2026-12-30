using System;
using System.Collections.Generic;
using System.Linq;
using System.Net.Http;
using System.Text.Json;
using System.Threading.Tasks;
using Metro360Studio.Models;
using SkiaSharp;

namespace Metro360Studio.Services;

/// <summary>
/// Free zero-API-key online cover art search & 512x512 Xbox 360 Metro tile formatter.
/// Sources: Official Xbox 360 boxart CDN, XboxUnity TitleList/CoverInfo, and Steam Store Search.
/// </summary>
public sealed class CoverSearchService
{
    private static readonly HttpClient Http = CreateClient();

    private static HttpClient CreateClient()
    {
        var handler = new HttpClientHandler { AllowAutoRedirect = true };
        var client = new HttpClient(handler) { Timeout = TimeSpan.FromSeconds(10) };
        client.DefaultRequestHeaders.TryAddWithoutValidation("User-Agent", "Metro360Studio/1.0");
        return client;
    }

    private static bool IsEightHex(string? s)
    {
        if (string.IsNullOrWhiteSpace(s) || s.Length != 8) return false;
        return s.All(c => (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f'));
    }

    private static async Task<bool> UrlExistsAsync(string url)
    {
        try
        {
            using var req = new HttpRequestMessage(HttpMethod.Get, url);
            using var resp = await Http.SendAsync(req, HttpCompletionOption.ResponseHeadersRead);
            return resp.IsSuccessStatusCode;
        }
        catch
        {
            return false;
        }
    }

    public async Task<List<CoverSearchResult>> SearchCoversAsync(string query, string? titleId, string kind)
    {
        var results = new List<CoverSearchResult>();
        var seenUrls = new HashSet<string>(StringComparer.OrdinalIgnoreCase);

        void AddUnique(CoverSearchResult r)
        {
            if (seenUrls.Add(r.ImageUrl))
                results.Add(r);
        }

        var tid = (titleId ?? "").Trim().ToUpperInvariant();
        if (IsEightHex(tid))
        {
            // 1. Official Xbox 360 front boxart CDN (instant plain HTTP, crisp 219x300 JPEG)
            var cdnUrl = $"http://download.xbox.com/content/images/66acd000-77fe-1000-9115-d802{tid.ToLowerInvariant()}/1033/boxartlg.jpg";
            if (await UrlExistsAsync(cdnUrl))
            {
                AddUnique(new CoverSearchResult("Xbox CDN", string.IsNullOrWhiteSpace(query) ? tid : query, tid, cdnUrl, false, "Official Boxart"));
            }

            // 2. XboxUnity high-res full-wraparound covers (direct assets.xboxunity.net avoids malformed 301)
            await AddXboxUnityCoversForTidAsync(tid, string.IsNullOrWhiteSpace(query) ? tid : query, 6, AddUnique);
        }

        var q = (query ?? "").Trim();
        if (q.Length >= 2)
        {
            // 3. XboxUnity TitleList search by name
            try
            {
                var url = $"https://xboxunity.net/Resources/Lib/TitleList.php?page=0&count=6&search={Uri.EscapeDataString(q)}&sort=3&direction=1&category=0&filter=0";
                var json = await Http.GetStringAsync(url);
                using var doc = JsonDocument.Parse(json);
                if (doc.RootElement.TryGetProperty("Items", out var items) && items.ValueKind == JsonValueKind.Array)
                {
                    int checkedCount = 0;
                    foreach (var it in items.EnumerateArray())
                    {
                        if (checkedCount >= 4) break;
                        var mtid = it.TryGetProperty("TitleID", out var tp) ? (tp.GetString() ?? "").ToUpperInvariant() : "";
                        var mname = it.TryGetProperty("Name", out var np) ? (np.GetString() ?? mtid) : mtid;
                        if (!IsEightHex(mtid)) continue;
                        checkedCount++;

                        var cdnUrl = $"http://download.xbox.com/content/images/66acd000-77fe-1000-9115-d802{mtid.ToLowerInvariant()}/1033/boxartlg.jpg";
                        if (await UrlExistsAsync(cdnUrl))
                        {
                            AddUnique(new CoverSearchResult("Xbox CDN", mname, mtid, cdnUrl, false, mtid));
                        }
                        await AddXboxUnityCoversForTidAsync(mtid, mname, 2, AddUnique);
                    }
                }
            }
            catch { }

            // 4. Steam Store Search fallback (great for multiplatform games, indies, and apps)
            try
            {
                var surl = $"https://store.steampowered.com/api/storesearch/?term={Uri.EscapeDataString(q)}&l=english&cc=US";
                var sjson = await Http.GetStringAsync(surl);
                using var sdoc = JsonDocument.Parse(sjson);
                if (sdoc.RootElement.TryGetProperty("items", out var sitems) && sitems.ValueKind == JsonValueKind.Array)
                {
                    int taken = 0;
                    foreach (var it in sitems.EnumerateArray())
                    {
                        if (taken >= 6) break;
                        if (!it.TryGetProperty("id", out var idp)) continue;
                        var id = idp.GetInt64();
                        var name = it.TryGetProperty("name", out var np) ? (np.GetString() ?? q) : q;
                        var chosenUrl = $"https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/{id}/header.jpg";
                        var subtitle = kind == "app" ? "App / Art" : "Header Art";
                        if (kind != "app")
                        {
                            var v2x = $"https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/{id}/library_600x900_2x.jpg";
                            var v1x = $"https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/{id}/library_600x900.jpg";
                            if (await UrlExistsAsync(v2x))
                            {
                                chosenUrl = v2x;
                                subtitle = "Portrait 2x";
                            }
                            else if (await UrlExistsAsync(v1x))
                            {
                                chosenUrl = v1x;
                                subtitle = "Portrait";
                            }
                        }
                        AddUnique(new CoverSearchResult("Steam", name, "", chosenUrl, false, subtitle));
                        taken++;
                    }
                }
            }
            catch { }
        }

        return results;
    }

    private static async Task AddXboxUnityCoversForTidAsync(string tid, string title, int maxCount, Action<CoverSearchResult> add)
    {
        try
        {
            var url = $"https://xboxunity.net/Resources/Lib/CoverInfo.php?titleid={tid.ToUpperInvariant()}";
            var json = await Http.GetStringAsync(url);
            using var doc = JsonDocument.Parse(json);
            if (!doc.RootElement.TryGetProperty("Covers", out var covers) || covers.ValueKind != JsonValueKind.Array)
                return;

            int taken = 0;
            foreach (var c in covers.EnumerateArray())
            {
                if (taken >= maxCount) break;
                var cid = c.TryGetProperty("CoverID", out var cp) ? (cp.GetString() ?? "") : "";
                if (string.IsNullOrWhiteSpace(cid)) continue;
                var rating = c.TryGetProperty("Rating", out var rp) ? rp.ToString() : "";
                var directUrl = $"http://assets.xboxunity.net/web/Covers/{tid.ToUpperInvariant()}/{cid}/Cover.jpg";
                add(new CoverSearchResult("XboxUnity", title, tid, directUrl, true, $"★{rating} HD Front"));
                taken++;
            }
        }
        catch { }
    }

    public async Task<byte[]> DownloadBytesAsync(string url)
    {
        try
        {
            return await Http.GetByteArrayAsync(url);
        }
        catch (HttpRequestException) when (url.Contains("assets.xboxunity.net/", StringComparison.OrdinalIgnoreCase) &&
                                           url.EndsWith("/Cover.jpg", StringComparison.OrdinalIgnoreCase))
        {
            return await Http.GetByteArrayAsync(url[..^4] + ".png");
        }
    }

    public async Task<byte[]> DownloadAndFormatTileCoverAsync(string url, bool cropXboxFrontCover, string accentHex = "107C10", string kind = "game")
    {
        var raw = await DownloadBytesAsync(url);
        return FormatImageAsTileCover(raw, cropXboxFrontCover, accentHex, kind: kind);
    }

    public static byte[] FormatImageAsTileCover(byte[] rawBytes, bool cropXboxFrontCover, string accentHex = "107C10", int size = 512, int quality = 92, string kind = "game")
    {
        using var decoded = SKBitmap.Decode(rawBytes)
            ?? throw new InvalidOperationException("Не удалось декодировать изображение.");

        // If full XboxUnity wraparound (e.g. 900x600), crop the front cover (right ~47.2%).
        SKRectI srcRect = new SKRectI(0, 0, decoded.Width, decoded.Height);
        if (cropXboxFrontCover && decoded.Width > decoded.Height * 1.25f)
        {
            int cropX = (int)Math.Round(decoded.Width * 0.528);
            int cropW = decoded.Width - cropX;
            if (cropW > 64)
                srcRect = new SKRectI(cropX, 0, decoded.Width, decoded.Height);
        }

        bool isApp = string.Equals(kind, "app", StringComparison.OrdinalIgnoreCase);
        int dstW = isApp ? size : 438;
        int dstH = isApp ? size : 600;
        var srcF = new SKRect(srcRect.Left, srcRect.Top, srcRect.Right, srcRect.Bottom);
        float sw = Math.Max(1f, srcRect.Width);
        float sh = Math.Max(1f, srcRect.Height);
        float aspect = sw / sh;

        using var surface = SKSurface.Create(new SKImageInfo(dstW, dstH, SKColorType.Rgba8888, SKAlphaType.Opaque));
        var canvas = surface.Canvas;
        canvas.Clear(new SKColor(18, 20, 24));

        bool fullBleed = isApp ? (aspect >= 0.80f && aspect <= 1.25f) : (aspect <= 0.88f);
        if (fullBleed)
        {
            float fillScale = Math.Max(dstW / sw, dstH / sh);
            float dw = sw * fillScale;
            float dh = sh * fillScale;
            var dst = new SKRect((dstW - dw) / 2f, (dstH - dh) / 2f, (dstW + dw) / 2f, (dstH + dh) / 2f);
            using var artPaint = new SKPaint { IsAntialias = true, FilterQuality = SKFilterQuality.High };
            canvas.DrawBitmap(decoded, srcF, dst, artPaint);
        }
        else
        {
            // Blurred darkened backdrop filling the target canvas with zero ugly bars.
            using (var blurPaint = new SKPaint
            {
                IsAntialias = true,
                ImageFilter = SKImageFilter.CreateBlur(18, 18),
                ColorFilter = SKColorFilter.CreateBlendMode(new SKColor(0, 0, 0, 145), SKBlendMode.SrcOver),
            })
            {
                float fillScale = Math.Max(dstW / sw, dstH / sh);
                float dw = sw * fillScale;
                float dh = sh * fillScale;
                var bgDst = new SKRect((dstW - dw) / 2f, (dstH - dh) / 2f, (dstW + dw) / 2f, (dstH + dh) / 2f);
                canvas.DrawBitmap(decoded, srcF, bgDst, blurPaint);
            }

            // Crisp centered foreground art filling canvas width cleanly.
            float targetW = dstW;
            float targetH = targetW / aspect;
            if (targetH > dstH)
            {
                targetH = dstH;
                targetW = targetH * aspect;
            }
            var artDst = new SKRect((dstW - targetW) / 2f, (dstH - targetH) / 2f, (dstW + targetW) / 2f, (dstH + targetH) / 2f);

            using (var shPaint = new SKPaint
            {
                Color = new SKColor(0, 0, 0, 150),
                MaskFilter = SKMaskFilter.CreateBlur(SKBlurStyle.Normal, 10),
            })
            {
                canvas.DrawRect(artDst, shPaint);
            }

            using var artPaint = new SKPaint { IsAntialias = true, FilterQuality = SKFilterQuality.High };
            canvas.DrawBitmap(decoded, srcF, artDst, artPaint);
        }

        using var img = surface.Snapshot();
        using var data = img.Encode(SKEncodedImageFormat.Jpeg, quality);
        return data.ToArray();
    }

    public static byte[] RenderIconTileJpeg(string title, string glyph, string accentHex = "107C10", int size = 512, int quality = 92)
    {
        var pal = Catalog.DeriveTileColors(accentHex);
        using var surface = SKSurface.Create(new SKImageInfo(size, size, SKColorType.Rgba8888, SKAlphaType.Opaque));
        var canvas = surface.Canvas;

        using (var bg = new SKPaint())
        {
            bg.Shader = SKShader.CreateLinearGradient(
                new SKPoint(0, 0), new SKPoint(0, size),
                new[] { new SKColor(pal.HeroR, pal.HeroG, pal.HeroB), new SKColor(pal.DarkR, pal.DarkG, pal.DarkB) },
                new[] { 0f, 1f },
                SKShaderTileMode.Clamp);
            canvas.DrawRect(0, 0, size, size, bg);
        }

        using (var top = new SKPaint { Color = new SKColor(pal.SheenR, pal.SheenG, pal.SheenB, 180) })
            canvas.DrawRect(0, 0, size, 6, top);

        using var path = SKPath.ParseSvgPathData(Catalog.SvgPathForGlyph(glyph));
        if (path != null)
        {
            using var gPaint = new SKPaint { Color = SKColors.White, IsAntialias = true, Style = SKPaintStyle.Fill };
            float gSize = size * 0.42f;
            float sc = gSize / 24f;
            canvas.Save();
            canvas.Translate((size - gSize) / 2f, (size - gSize) / 2f - 28f);
            canvas.Scale(sc, sc);
            canvas.DrawPath(path, gPaint);
            canvas.Restore();
        }

        using var img = surface.Snapshot();
        using var data = img.Encode(SKEncodedImageFormat.Jpeg, quality);
        return data.ToArray();
    }
}
