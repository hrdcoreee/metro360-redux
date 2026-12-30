using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Text;
using System.Threading.Tasks;
using Metro360Studio.Models;

namespace Metro360Studio.Services;

/// <summary>
/// Pure layout-only LAN client for metro360-redux plugin (TCP/UDP 36088).
/// Zero XBDM dependency — operates strictly inside metro360:\ on Xbox 360.
/// </summary>
public sealed class MetroSyncClient
{
    public const int DefaultPort = 36088;
    public int Port { get; set; } = DefaultPort;
    public int TimeoutMs { get; set; } = 5000;

    public async Task<List<DiscoveredConsole>> DiscoverAsync(TimeSpan? wait = null)
    {
        var timeout = wait ?? TimeSpan.FromSeconds(2.0);
        var results = new Dictionary<string, DiscoveredConsole>(StringComparer.OrdinalIgnoreCase);

        using var udp = new UdpClient(0);
        udp.EnableBroadcast = true;
        var payload = Encoding.ASCII.GetBytes("METRO360_DISCOVER");

        var targets = new HashSet<string> { "255.255.255.255" };
        try
        {
            foreach (var nic in NetworkInterface.GetAllNetworkInterfaces())
            {
                if (nic.OperationalStatus != OperationalStatus.Up) continue;
                foreach (var ua in nic.GetIPProperties().UnicastAddresses)
                {
                    if (ua.Address.AddressFamily != AddressFamily.InterNetwork) continue;
                    var ip = ua.Address.GetAddressBytes();
                    var mask = ua.IPv4Mask?.GetAddressBytes();
                    if (mask == null || mask.Length != 4) continue;
                    var bcast = new byte[4];
                    for (int i = 0; i < 4; i++) bcast[i] = (byte)(ip[i] | ~mask[i]);
                    targets.Add(new IPAddress(bcast).ToString());
                }
            }
        }
        catch { }

        foreach (var t in targets)
        {
            try { await udp.SendAsync(payload, payload.Length, t, Port); } catch { }
        }

        var deadline = DateTime.UtcNow + timeout;
        while (DateTime.UtcNow < deadline)
        {
            var rem = deadline - DateTime.UtcNow;
            if (rem <= TimeSpan.Zero) break;
            var recvTask = udp.ReceiveAsync();
            var completed = await Task.WhenAny(recvTask, Task.Delay(rem));
            if (completed != recvTask) break;

            var res = await recvTask;
            var text = Encoding.UTF8.GetString(res.Buffer).Trim();
            if (!text.StartsWith("METRO360_HELLO|", StringComparison.Ordinal)) continue;

            var kv = text.Split('|').Skip(1)
                .Select(p => p.Split('=', 2))
                .Where(a => a.Length == 2)
                .ToDictionary(a => a[0], a => a[1], StringComparer.OrdinalIgnoreCase);

            var host = res.RemoteEndPoint.Address.ToString();
            int port = kv.TryGetValue("port", out var ps) && int.TryParse(ps, out var p) ? p : Port;
            results[host] = new DiscoveredConsole(
                host,
                port,
                kv.GetValueOrDefault("ver", "1"),
                kv.GetValueOrDefault("build", "17559"),
                kv.GetValueOrDefault("active", ""),
                kv.GetValueOrDefault("accent", ""));
        }

        return results.Values.ToList();
    }

    private async Task<TcpClient> ConnectAsync(string host)
    {
        var tcp = new TcpClient();
        tcp.SendTimeout = TimeoutMs;
        tcp.ReceiveTimeout = TimeoutMs;
        var connectTask = tcp.ConnectAsync(host.Trim(), Port);
        var done = await Task.WhenAny(connectTask, Task.Delay(TimeoutMs));
        if (done != connectTask)
        {
            tcp.Dispose();
            throw new TimeoutException($"Таймаут подключения к {host}:{Port}");
        }
        await connectTask;
        return tcp;
    }

    private static async Task<string> ReadLineAsync(NetworkStream ns)
    {
        var bytes = new List<byte>(64);
        var one = new byte[1];
        while (true)
        {
            int n = await ns.ReadAsync(one, 0, 1);
            if (n <= 0) break;
            if (one[0] == '\r') continue;
            if (one[0] == '\n') break;
            bytes.Add(one[0]);
            if (bytes.Count > 1024) break;
        }
        return Encoding.UTF8.GetString(bytes.ToArray());
    }

    private static async Task<byte[]> ReadExactAsync(NetworkStream ns, int len)
    {
        var buf = new byte[len];
        int got = 0;
        while (got < len)
        {
            int n = await ns.ReadAsync(buf, got, len - got);
            if (n <= 0) throw new EndOfStreamException($"Оборвано соединение ({got}/{len})");
            got += n;
        }
        return buf;
    }

    public async Task<DiscoveredConsole> PingAsync(string host)
    {
        using var tcp = await ConnectAsync(host);
        using var ns = tcp.GetStream();
        var cmd = Encoding.ASCII.GetBytes("PING\n");
        await ns.WriteAsync(cmd, 0, cmd.Length);
        var resp = await ReadLineAsync(ns);
        if (!resp.StartsWith("OK METRO360 ", StringComparison.Ordinal))
            throw new InvalidOperationException($"Неожиданный ответ: {resp}");
        var parts = resp.Split(' ', StringSplitOptions.RemoveEmptyEntries);
        return new DiscoveredConsole(
            host,
            Port,
            parts.Length > 2 ? parts[2] : "1",
            parts.Length > 3 ? parts[3] : "17559",
            parts.Length > 4 ? parts[4] : "");
    }

    public async Task<string> GetHomeAsync(string host)
    {
        using var tcp = await ConnectAsync(host);
        using var ns = tcp.GetStream();
        var cmd = Encoding.ASCII.GetBytes("GET_HOME\n");
        await ns.WriteAsync(cmd, 0, cmd.Length);
        var hdr = await ReadLineAsync(ns);
        if (!hdr.StartsWith("OK ", StringComparison.Ordinal))
            throw new InvalidOperationException($"GET_HOME: {hdr}");
        int len = int.Parse(hdr[3..].Trim());
        var body = await ReadExactAsync(ns, len);
        return Encoding.UTF8.GetString(body);
    }

    public async Task<List<string>> ListPresetsAsync(string host)
    {
        using var tcp = await ConnectAsync(host);
        using var ns = tcp.GetStream();
        var cmd = Encoding.ASCII.GetBytes("LIST_PRESETS\n");
        await ns.WriteAsync(cmd, 0, cmd.Length);
        var hdr = await ReadLineAsync(ns);
        if (!hdr.StartsWith("OK ", StringComparison.Ordinal))
            throw new InvalidOperationException($"LIST_PRESETS: {hdr}");
        int count = int.Parse(hdr[3..].Trim());
        var list = new List<string>(count);
        for (int i = 0; i < count; i++)
            list.Add(await ReadLineAsync(ns));
        return list;
    }

    private async Task PutBinaryAsync(string host, string cmdHeader, byte[] data)
    {
        using var tcp = await ConnectAsync(host);
        using var ns = tcp.GetStream();
        var hdr = Encoding.ASCII.GetBytes(cmdHeader + "\n");
        await ns.WriteAsync(hdr, 0, hdr.Length);
        await ns.WriteAsync(data, 0, data.Length);
        await ns.FlushAsync();
        var resp = await ReadLineAsync(ns);
        if (!resp.StartsWith("OK ", StringComparison.Ordinal))
            throw new InvalidOperationException($"{cmdHeader}: {resp}");
    }

    public async Task PutHomeAsync(string host, string xml, bool reload = false)
    {
        var bytes = Encoding.UTF8.GetBytes(xml);
        await PutBinaryAsync(host, $"PUT_HOME {bytes.Length}", bytes);
        if (reload)
            await ReloadDashAsync(host);
    }

    public async Task ReloadDashAsync(string host)
    {
        using var tcp = await ConnectAsync(host);
        using var ns = tcp.GetStream();
        var cmd = Encoding.ASCII.GetBytes("RELOAD\n");
        await ns.WriteAsync(cmd, 0, cmd.Length);
        var resp = await ReadLineAsync(ns);
        if (!resp.StartsWith("OK", StringComparison.Ordinal))
            throw new InvalidOperationException($"RELOAD: {resp}");
    }

    public async Task<string> GetAccentAsync(string host)
    {
        using var tcp = await ConnectAsync(host);
        using var ns = tcp.GetStream();
        var cmd = Encoding.ASCII.GetBytes("GET_ACCENT\n");
        await ns.WriteAsync(cmd, 0, cmd.Length);
        var resp = await ReadLineAsync(ns);
        if (!resp.StartsWith("OK ", StringComparison.Ordinal))
            throw new InvalidOperationException($"GET_ACCENT: {resp}");
        return Catalog.NormalizeHex(resp[3..].Trim());
    }

    public async Task<string> PutAccentAsync(string host, string hex, bool reload = false)
    {
        var norm = Catalog.NormalizeHex(hex);
        using var tcp = await ConnectAsync(host);
        using var ns = tcp.GetStream();
        var cmdStr = reload ? $"PUT_ACCENT {norm} RELOAD\n" : $"PUT_ACCENT {norm}\n";
        var cmd = Encoding.ASCII.GetBytes(cmdStr);
        await ns.WriteAsync(cmd, 0, cmd.Length);
        var resp = await ReadLineAsync(ns);
        if (!resp.StartsWith("OK ", StringComparison.Ordinal))
            throw new InvalidOperationException($"PUT_ACCENT: {resp}");
        return Catalog.NormalizeHex(resp[3..].Trim());
    }

    public async Task DeletePresetRemoteAsync(string host, string id)
    {
        using var tcp = await ConnectAsync(host);
        using var ns = tcp.GetStream();
        var cmd = Encoding.ASCII.GetBytes($"DEL_PRESET {id}\n");
        await ns.WriteAsync(cmd, 0, cmd.Length);
        var resp = await ReadLineAsync(ns);
        if (!resp.StartsWith("OK", StringComparison.Ordinal))
            throw new InvalidOperationException($"DEL_PRESET: {resp}");
    }

    public async Task SyncPresetsAsync(string host, PresetStore store, IProgress<string>? progress = null)
    {
        var presets = store.LoadIndex();
        var layoutsRu = Encoding.UTF8.GetBytes(LayoutXmlCodec.BuildLayoutsManifestXml(presets, AppLang.Ru));
        var layoutsEn = Encoding.UTF8.GetBytes(LayoutXmlCodec.BuildLayoutsManifestXml(presets, AppLang.En));
        progress?.Report(Loc.T("Отправка layouts.xml...", "Uploading layouts.xml..."));
        await PutBinaryAsync(host, $"PUT_LAYOUTS {layoutsRu.Length}", layoutsRu);
        await PutBinaryAsync(host, $"PUT_LAYOUTS_EN {layoutsEn.Length}", layoutsEn);

        foreach (var p in presets)
        {
            var xmlPath = Path.Combine(store.LayoutsDir, p.File);
            if (File.Exists(xmlPath))
            {
                progress?.Report(Loc.T($"Отправка пресета {p.Title}...", $"Uploading preset {p.Id}..."));
                var xbytes = await File.ReadAllBytesAsync(xmlPath);
                await PutBinaryAsync(host, $"PUT_PRESET {p.File} {xbytes.Length}", xbytes);
            }
            var jpgPath = Path.Combine(store.PreviewsDir, p.Preview);
            if (File.Exists(jpgPath))
            {
                progress?.Report(Loc.T($"Отправка превью {p.Title}...", $"Uploading preview {p.Id}..."));
                var jbytes = await File.ReadAllBytesAsync(jpgPath);
                await PutBinaryAsync(host, $"PUT_PREVIEW {p.Preview} {jbytes.Length}", jbytes);
            }
            var enJpgName = $"{p.Id}_en.jpg";
            var enJpgPath = Path.Combine(store.PreviewsDir, enJpgName);
            if (File.Exists(enJpgPath))
            {
                var ebytes = await File.ReadAllBytesAsync(enJpgPath);
                await PutBinaryAsync(host, $"PUT_PREVIEW {enJpgName} {ebytes.Length}", ebytes);
            }
        }
        progress?.Report(Loc.T($"Синхронизировано пресетов: {presets.Count}", $"Synced presets: {presets.Count}"));
    }

    public async Task<List<ScannedMediaEntry>> ScanMediaAsync(string host)
    {
        using var tcp = await ConnectAsync(host);
        using var ns = tcp.GetStream();
        var cmd = Encoding.ASCII.GetBytes("SCAN_MEDIA\n");
        await ns.WriteAsync(cmd, 0, cmd.Length);
        var hdr = await ReadLineAsync(ns);
        if (!hdr.StartsWith("OK ", StringComparison.Ordinal))
            throw new InvalidOperationException($"SCAN_MEDIA: {hdr}");
        int count = int.Parse(hdr[3..].Trim());
        var list = new List<ScannedMediaEntry>(count);
        for (int i = 0; i < count; i++)
        {
            var line = await ReadLineAsync(ns);
            var parts = line.Split('|', 4);
            if (parts.Length == 4)
            {
                list.Add(new ScannedMediaEntry(parts[0].Trim(), parts[1].Trim(), parts[2].Trim(), parts[3].Trim()));
            }
        }
        return list;
    }

    public async Task<byte[]?> GetCoverBytesAsync(string host, string coverFile)
    {
        if (string.IsNullOrWhiteSpace(coverFile)) return null;
        using var tcp = await ConnectAsync(host);
        using var ns = tcp.GetStream();
        var cmd = Encoding.ASCII.GetBytes($"GET_COVER {coverFile.Trim()}\n");
        await ns.WriteAsync(cmd, 0, cmd.Length);
        var hdr = await ReadLineAsync(ns);
        if (!hdr.StartsWith("OK ", StringComparison.Ordinal))
            return null;
        int len = int.Parse(hdr[3..].Trim());
        if (len <= 0) return null;
        return await ReadExactAsync(ns, len);
    }

    public async Task<string> GetLibraryJsonAsync(string host)
    {
        using var tcp = await ConnectAsync(host);
        using var ns = tcp.GetStream();
        var cmd = Encoding.ASCII.GetBytes("GET_LIBRARY\n");
        await ns.WriteAsync(cmd, 0, cmd.Length);
        var hdr = await ReadLineAsync(ns);
        if (!hdr.StartsWith("OK ", StringComparison.Ordinal))
            throw new InvalidOperationException($"GET_LIBRARY: {hdr}");
        int len = int.Parse(hdr[3..].Trim());
        var body = await ReadExactAsync(ns, len);
        return Encoding.UTF8.GetString(body);
    }

    public async Task SyncLibraryAsync(string host, PresetStore store, LibraryCollection lib, IProgress<string>? progress = null)
    {
        store.SaveLibrary(lib);

        var libBytes = await File.ReadAllBytesAsync(store.LibraryJsonPath);
        progress?.Report(Loc.T("Отправка library.json...", "Uploading library.json..."));
        await PutBinaryAsync(host, $"PUT_LIBRARY {libBytes.Length}", libBytes);

        var allCovers = lib.Games.Concat(lib.Apps)
            .Select(x => x.CoverFile)
            .Where(c => !string.IsNullOrWhiteSpace(c))
            .Distinct(StringComparer.OrdinalIgnoreCase)
            .ToList();

        int idx = 0;
        foreach (var cov in allCovers)
        {
            idx++;
            var path = Path.Combine(store.CoversDir, cov);
            if (!File.Exists(path)) continue;
            progress?.Report(Loc.T($"Обложка {idx}/{allCovers.Count}: {cov}", $"Cover {idx}/{allCovers.Count}: {cov}"));
            var cbytes = await File.ReadAllBytesAsync(path);
            await PutBinaryAsync(host, $"PUT_COVER {cov} {cbytes.Length}", cbytes);
        }

        progress?.Report(Loc.T("Обновление дашборда (Мои игры / Приложения)...", "Reloading dashboard (My Games / Apps)..."));
        await ReloadDashAsync(host);

        progress?.Report(Loc.T(
            $"Синхронизировано в системные Мои игры / Приложения: игр {lib.Games.Count}, приложений {lib.Apps.Count}, обложек {allCovers.Count}",
            $"Synced to stock My Games / Apps: {lib.Games.Count} games, {lib.Apps.Count} apps, {allCovers.Count} covers"));
    }
}
