using System;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using Avalonia;
using Metro360Studio.Services;

namespace Metro360Studio;

internal static class Program
{
    [STAThread]
    public static int Main(string[] args)
    {
        if (args.Length >= 1 && string.Equals(args[0], "--regen-previews", StringComparison.OrdinalIgnoreCase))
        {
            var store = new PresetStore();
            var list = store.LoadIndex();
            foreach (var p in list)
            {
                var m = store.LoadPresetModel(p.Id);
                var enJpg = PreviewRenderer.RenderCardJpeg(m, p.Title, p.Subtitle, 512, 92, AppLang.En);
                File.WriteAllBytes(Path.Combine(store.PreviewsDir, $"{p.Id}_en.jpg"), enJpg);
                Console.WriteLine($"Generated {p.Id}_en.jpg ({enJpg.Length} B)");
            }
            File.WriteAllText(store.LayoutsManifestPath, LayoutXmlCodec.BuildLayoutsManifestXml(list, AppLang.Ru));
            File.WriteAllText(store.LayoutsManifestEnPath, LayoutXmlCodec.BuildLayoutsManifestXml(list, AppLang.En));
            Console.WriteLine("REGEN_OK: layouts.xml + layouts_en.xml + *_en.jpg");
            return 0;
        }
        if (args.Length >= 1 && string.Equals(args[0], "--self-test", StringComparison.OrdinalIgnoreCase))
        {
            string? host = args.Length >= 2 ? args[1] : null;
            return RunSelfTest(host).GetAwaiter().GetResult();
        }

        BuildAvaloniaApp().StartWithClassicDesktopLifetime(args);
        return 0;
    }

    public static AppBuilder BuildAvaloniaApp()
        => AppBuilder.Configure<App>()
            .UsePlatformDetect()
            .LogToTrace();

    private static async Task<int> RunSelfTest(string? host)
    {
        Console.WriteLine("Metro360Studio self-test starting...");
        var store = new PresetStore();
        var presets = store.LoadIndex();
        Console.WriteLine($"Presets loaded: {presets.Count} ({string.Join(", ", presets.Select(p => p.Id))})");
        if (presets.Count < 1)
            throw new InvalidOperationException("No presets found.");

        foreach (var p in presets)
        {
            var m = store.LoadPresetModel(p.Id);
            var xml = LayoutXmlCodec.BuildDashHomeXml(m);
            var round = LayoutXmlCodec.ParseDashHomeXml(xml);
            if (round.Channels.Count != m.Channels.Count)
                throw new InvalidOperationException($"Round-trip channel mismatch for {p.Id}");

            var jpg = PreviewRenderer.RenderCardJpeg(m, p.Title, p.Subtitle, 512, 92);
            if (jpg.Length < 10000 || jpg[0] != 0xFF || jpg[1] != 0xD8)
                throw new InvalidOperationException($"Invalid JPEG generated for {p.Id}");
            Console.WriteLine($"  OK {p.Id}: {m.Channels.Count} channels, XML={xml.Length} B, JPG={jpg.Length} B");
        }

        var client = new MetroSyncClient();
        var found = await client.DiscoverAsync(TimeSpan.FromSeconds(2.5));
        Console.WriteLine($"UDP discovery (port {MetroSyncClient.DefaultPort}): {found.Count} console(s)");
        foreach (var c in found)
            Console.WriteLine($"  FOUND {c.Host}:{c.Port} ver={c.Version} build={c.Build} active={c.ActiveLayout}");

        if (!string.IsNullOrWhiteSpace(host))
        {
            var ping = await client.PingAsync(host);
            Console.WriteLine($"TCP PING {host}: ver={ping.Version} build={ping.Build} active={ping.ActiveLayout}");
            var home = await client.GetHomeAsync(host);
            Console.WriteLine($"TCP GET_HOME {host}: {home.Length} B, valid={home.Contains("<manifest")}");
            var list = await client.ListPresetsAsync(host);
            Console.WriteLine($"TCP LIST_PRESETS {host}: [{string.Join(", ", list)}]");
        }

        Console.WriteLine("SELF_TEST_OK");
        return 0;
    }
}
