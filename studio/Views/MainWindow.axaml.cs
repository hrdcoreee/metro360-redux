using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.Shapes;
using Avalonia.Input;
using Avalonia.Interactivity;
using Avalonia.Layout;
using Avalonia.Media;
using Avalonia.Media.Imaging;
using Avalonia.Platform.Storage;
using Metro360Studio.Models;
using Metro360Studio.Services;
using Path = System.IO.Path;

namespace Metro360Studio.Views;

public partial class MainWindow : Window
{
    private readonly PresetStore _store = new();
    private readonly MetroSyncClient _sync = new();
    private readonly CoverSearchService _covers = new();

    private DashManifest _model = new();
    private LibraryCollection _library = new();
    private string _workspaceMode = "layout"; // "layout", "game", "app"
    private int _selectedLibIdx = -1;
    private string _presetId = "grid4x2";
    private string _presetTitle = "Сетка 4×2";
    private string _presetSubtitle = "";
    private string _accentHex = "107C10";
    private int _activeChannelIdx;
    private int _selectedSlotIdx;
    private bool _suppressEvents;

    public MainWindow()
    {
        InitializeComponent();
        _accentHex = _store.LoadAccentHex();
        _library = _store.LoadLibrary();
        _suppressEvents = true;
        AccentHexBox.Text = "#" + _accentHex;
        _suppressEvents = false;
        ApplyLocalization();
        PopulateActionCombo();
        ApplyAccentChrome();
        LoadInitialState();
        Opened += async (_, _) => await TryAutoPullAccentAsync();
    }

    private async Task TryAutoPullAccentAsync()
    {
        try
        {
            var host = XboxHost;
            if (string.IsNullOrWhiteSpace(host)) return;
            var remoteAccent = await _sync.GetAccentAsync(host);
            SetAccentHex(remoteAccent);
            SetXboxStatus(true, $"{host} • #{remoteAccent}");
        }
        catch { }
    }

    private void ApplyLocalization()
    {
        Title = Loc.T("Metro360 Studio — Редактор макета Xbox 360", "Metro360 Studio — Xbox 360 Layout Editor");
        BtnModeLayout.Content = Loc.T("Макет", "Layout");
        BtnModeGames.Content = Loc.T("Игры", "Games");
        BtnModeApps.Content = Loc.T("Приложения", "Apps");
        BtnLang.Content = Loc.IsRu ? "RU" : "EN";
        BtnSavePreset.Content = Loc.T("Сохранить пресет", "Save Preset");
        BtnImportXml.Content = Loc.T("Импорт XML", "Import XML");
        BtnExportXml.Content = Loc.T("Экспорт XML", "Export XML");
        BtnExportUsb.Content = Loc.T("На USB", "To USB");
        BtnDiscover.Content = Loc.T("Найти Xbox", "Find Xbox");
        BtnPing.Content = Loc.T("Связь", "Ping");
        BtnPull.Content = Loc.T("Считать", "Pull");
        BtnApplyReload.Content = Loc.T("Применить + Reload", "Apply + Reload");
        BtnSyncPresets.Content = Loc.T("Синхр. пресеты", "Sync Presets");
        LblAccentTitle.Text = Loc.T("ЦВЕТ АКЦЕНТА КОНСОЛИ", "CONSOLE ACCENT COLOR");
        BtnApplyAccent.Content = Loc.T("Применить цвет", "Apply Color");
        BtnLibPull.Content = Loc.T("Считать с Xbox", "Pull from Xbox");
        BtnLibScan.Content = Loc.T("Сканировать Xbox", "Scan Xbox");
        BtnLibAdd.Content = Loc.T("+ Добавить", "+ Add");
        BtnLibFetchAll.Content = Loc.T("Скачать все обложки", "Fetch All Covers");
        BtnLibSync.Content = Loc.T("Синхр. на Xbox", "Sync to Xbox");
        LblLibTitle.Text = Loc.T("Название (отображается на плитке)", "Title (shown on tile)");
        LblLibPath.Text = Loc.T("Путь запуска (.xex или @stfs:...)", "Launch path (.xex or @stfs:...)");
        LblLibTid.Text = Loc.T("TitleID (8 hex, для обложек Xbox)", "TitleID (8 hex, for Xbox covers)");
        BtnLibPin.Content = Loc.T("Закрепить в даш", "Pin to Dash");
        BtnLibDelete.Content = Loc.T("Удалить", "Delete");
        BtnLibLocalImg.Content = Loc.T("Картинка с ПК", "Local Image");
        BtnLibIconTile.Content = Loc.T("Плитка из иконки", "Icon Tile");
        BtnLibClearCover.Content = Loc.T("Убрать обложку", "Clear Cover");
        LblCoverSearch.Text = Loc.T("ПОИСК ОБЛОЖКИ В СЕТИ", "ONLINE COVER SEARCH");
        BtnLibSearchCover.Content = Loc.T("Найти", "Search");
        LibInspEmpty.Text = Loc.T("Выбери карточку слева, чтобы изменить название, путь запуска и обложку.", "Select a card on the left to edit title, launch path, and cover.");
        LibEmptyHint.Text = Loc.T("Список пуст. Нажми «Сканировать Xbox» или «+ Добавить».", "List is empty. Click \"Scan Xbox\" or \"+ Add\".");
        StatusText.Text = Loc.T("не подключено", "disconnected");
        FooterStatus.Text = Loc.T(
            "Готово • Режим: прямой протокол Metro360 (TCP/UDP 36088, без XBDM)",
            "Ready • Direct Metro360 protocol (TCP/UDP 36088, no XBDM)");
        UpdateWorkspaceVisibility();
    }

    private void ApplyAccentChrome()
    {
        var pal = Catalog.DeriveTileColors(_accentHex);
        var baseBrush = new SolidColorBrush(Color.FromRgb(pal.R, pal.G, pal.B));
        var midBrush = new SolidColorBrush(Color.FromRgb(pal.FocusMidR, pal.FocusMidG, pal.FocusMidB));
        var badgeBrush = new SolidColorBrush(Color.FromRgb(pal.BadgeR, pal.BadgeG, pal.BadgeB));
        BrandDot.Background = midBrush;
        AccentPreviewDot.Background = baseBrush;
        FooterPreset.Foreground = badgeBrush;
        RenderAccentSwatches();
    }

    private void SetAccentHex(string hex, bool updateTextBox = true)
    {
        _accentHex = Catalog.NormalizeHex(hex);
        _store.SaveAccentHex(_accentHex);
        if (updateTextBox)
        {
            _suppressEvents = true;
            AccentHexBox.Text = "#" + _accentHex;
            _suppressEvents = false;
        }
        ApplyAccentChrome();
        RenderTemplatesPanel();
        RenderXboxScreen();
        RefreshCardPreview();
        if (_workspaceMode != "layout") RenderLibraryView();
    }

    private void RenderAccentSwatches()
    {
        AccentSwatchesPanel.Children.Clear();
        foreach (var sw in Catalog.AccentSwatches)
        {
            var isAct = string.Equals(sw.Hex, _accentHex, StringComparison.OrdinalIgnoreCase);
            var col = Color.Parse("#" + sw.Hex);
            var btn = new Border
            {
                Width = 44,
                Height = 28,
                Margin = new Thickness(0, 0, 5, 5),
                CornerRadius = new CornerRadius(3),
                Background = new SolidColorBrush(col),
                BorderBrush = isAct ? Brushes.White : new SolidColorBrush(Color.FromArgb(90, 255, 255, 255)),
                BorderThickness = isAct ? new Thickness(2) : new Thickness(1),
                Cursor = new Cursor(StandardCursorType.Hand),
                Child = isAct
                    ? new TextBlock { Text = "✓", Foreground = Brushes.White, FontSize = 13, FontWeight = FontWeight.Bold, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center }
                    : null,
            };
            ToolTip.SetTip(btn, $"{(Loc.IsRu ? sw.NameRu : sw.NameEn)} (#{sw.Hex})");
            var hexCopy = sw.Hex;
            btn.PointerPressed += (_, _) => SetAccentHex(hexCopy);
            AccentSwatchesPanel.Children.Add(btn);
        }
    }

    private void OnAccentHexChanged(object? sender, TextChangedEventArgs e)
    {
        if (_suppressEvents) return;
        if (Catalog.TryParseHex(AccentHexBox.Text, out var hex))
        {
            SetAccentHex(hex, updateTextBox: false);
        }
    }

    private async void OnApplyAccentClick(object? sender, RoutedEventArgs e)
    {
        try
        {
            await _sync.PutAccentAsync(XboxHost, _accentHex, reload: true);
            SetXboxStatus(true, $"#{_accentHex}");
            FooterStatus.Text = Loc.T(
                $"Цвет акцента #{_accentHex} отправлен на {XboxHost} — dash.xex перезагружается",
                $"Accent #{_accentHex} sent to {XboxHost} — reloading dash.xex");
        }
        catch (Exception ex)
        {
            SetXboxStatus(false, Loc.T("ошибка цвета", "color error"));
            FooterStatus.Text = Loc.T("Ошибка применения цвета: ", "Accent apply error: ") + ex.Message;
        }
    }

    private void OnToggleLangClick(object? sender, RoutedEventArgs e)
    {
        Loc.Current = Loc.IsRu ? AppLang.En : AppLang.Ru;
        ApplyLocalization();
        PopulateActionCombo();
        RenderAll();
        RefreshCardPreview();
    }

    private void PopulateActionCombo()
    {
        ActionCombo.ItemsSource = Catalog.Actions
            .Select(a => Loc.IsRu ? a.Label : Catalog.TranslateToEnglish(a.DefaultDesc) + " (" + (string.IsNullOrEmpty(a.Cmd) ? "DiscInTray" : a.Cmd) + ")")
            .ToList();
        ActionCombo.SelectedIndex = -1;
    }

    private void LoadInitialState()
    {
        var presets = _store.LoadIndex();
        if (presets.Count > 0)
        {
            LoadPreset(presets[0].Id);
        }
        else
        {
            _model = PresetStore.CreateDefaultModel("epix://template6hd.xur");
            RenderAll();
        }
    }

    private void LoadPreset(string id)
    {
        var entry = _store.LoadIndex().FirstOrDefault(p => p.Id == id);
        _presetId = entry?.Id ?? id;
        _presetTitle = entry?.Title ?? id;
        _presetSubtitle = entry?.Subtitle ?? "";
        _model = _store.LoadPresetModel(_presetId);
        _activeChannelIdx = 0;
        _selectedSlotIdx = 0;

        _suppressEvents = true;
        MetaTitleBox.Text = _presetTitle;
        MetaSubBox.Text = _presetSubtitle;
        _suppressEvents = false;

        FooterPreset.Text = $"Пресет: {_presetTitle} ({_presetId}.xml)";
        RenderAll();
        RefreshCardPreview();
    }

    private DashChannel? CurrentChannel()
    {
        if (_model.Channels.Count == 0) return null;
        _activeChannelIdx = _model.Channels.Count == 0 ? 0 : Math.Clamp(_activeChannelIdx, 0, _model.Channels.Count - 1);
        return _model.Channels[_activeChannelIdx];
    }

    private DashSlot? CurrentSlot()
    {
        var ch = CurrentChannel();
        if (ch == null || _selectedSlotIdx < 0 || _selectedSlotIdx >= ch.Slots.Count) return null;
        return ch.Slots[_selectedSlotIdx];
    }

    private void RenderAll()
    {
        RenderPresetsPanel();
        RenderChannelsPanel();
        RenderTemplatesPanel();
        RenderXboxScreen();
        RenderInspector();
    }

    private void RenderPresetsPanel()
    {
        PresetsPanel.Children.Clear();
        var presets = _store.LoadIndex();
        foreach (var p in presets)
        {
            var isAct = p.Id == _presetId;
            var card = new Border
            {
                Width = 116,
                Margin = new Thickness(0, 0, 8, 8),
                Padding = new Thickness(4),
                CornerRadius = new CornerRadius(4),
                Background = Brush.Parse(isAct ? "#1E2D1D" : "#20252C"),
                BorderBrush = Brush.Parse(isAct ? "#58D04A" : "#2C333C"),
                BorderThickness = new Thickness(1),
                Cursor = new Cursor(StandardCursorType.Hand),
            };

            var stack = new StackPanel { Spacing = 4 };
            Bitmap? bmp = null;
            try
            {
                var bytes = _store.LoadPreviewBytes(p);
                using var ms = new MemoryStream(bytes);
                bmp = new Bitmap(ms);
            }
            catch { }

            stack.Children.Add(new Border
            {
                Width = 106,
                Height = 106,
                CornerRadius = new CornerRadius(2),
                ClipToBounds = true,
                Background = Brush.Parse("#0E1013"),
                Child = new Image { Source = bmp, Stretch = Stretch.UniformToFill },
            });

            var row = new DockPanel();
            var title = new TextBlock
            {
                Text = p.Title,
                FontSize = 11,
                FontWeight = FontWeight.SemiBold,
                TextTrimming = TextTrimming.CharacterEllipsis,
                VerticalAlignment = VerticalAlignment.Center,
            };
            if (presets.Count > 1)
            {
                var del = new Button
                {
                    Content = "×",
                    Padding = new Thickness(4, 0),
                    FontSize = 11,
                    Margin = new Thickness(3, 0, 0, 0),
                };
                del.Click += (_, e) =>
                {
                    e.Handled = true;
                    DeletePresetById(p.Id);
                };
                DockPanel.SetDock(del, Dock.Right);
                row.Children.Add(del);
            }
            row.Children.Add(title);
            stack.Children.Add(row);

            card.Child = stack;
            card.PointerPressed += (_, _) => LoadPreset(p.Id);
            PresetsPanel.Children.Add(card);
        }
    }

    private void RenderChannelsPanel()
    {
        ChannelsPanel.Children.Clear();
        var defId = (_model.DefaultChannelId ?? "").ToUpperInvariant();

        for (int i = 0; i < _model.Channels.Count; i++)
        {
            var idx = i;
            var ch = _model.Channels[i];
            var tpl = Catalog.GetTemplate(ch.Template);
            var isAct = idx == _activeChannelIdx;

            var b = new Border
            {
                Padding = new Thickness(8, 6),
                CornerRadius = new CornerRadius(3),
                Background = Brush.Parse(isAct ? "#1E2D1D" : "#20252C"),
                BorderBrush = Brush.Parse(isAct ? "#24A622" : "Transparent"),
                BorderThickness = new Thickness(1),
                Cursor = new Cursor(StandardCursorType.Hand),
            };
            var dock = new DockPanel();
            var badge = new TextBlock
            {
                Text = $"{ch.Slots.Count}/{tpl.Slots.Count}",
                FontSize = 10,
                Foreground = Brush.Parse("#98A2AE"),
                VerticalAlignment = VerticalAlignment.Center,
            };
            DockPanel.SetDock(badge, Dock.Right);
            dock.Children.Add(badge);

            var star = new TextBlock
            {
                Text = ch.Id.Equals(defId, StringComparison.OrdinalIgnoreCase) ? "★ " : "",
                Foreground = Brush.Parse("#58D04A"),
                FontSize = 12,
                VerticalAlignment = VerticalAlignment.Center,
            };
            DockPanel.SetDock(star, Dock.Left);
            dock.Children.Add(star);

            dock.Children.Add(new TextBlock
            {
                Text = Catalog.ResolveDisplayText(string.IsNullOrWhiteSpace(ch.Description) ? ch.Id : ch.Description),
                FontWeight = FontWeight.SemiBold,
                FontSize = 12,
                VerticalAlignment = VerticalAlignment.Center,
            });
            b.Child = dock;
            b.PointerPressed += (_, _) =>
            {
                _activeChannelIdx = idx;
                _selectedSlotIdx = 0;
                RenderAll();
            };
            ChannelsPanel.Children.Add(b);
        }

        var cur = CurrentChannel();
        if (cur != null)
        {
            _suppressEvents = true;
            ChIdBox.Text = cur.Id;
            ChDescBox.Text = Catalog.ResolveDisplayText(cur.Description);
            ChDefaultCheck.IsChecked = cur.Id.Equals(defId, StringComparison.OrdinalIgnoreCase);
            _suppressEvents = false;
        }
    }

    private void RenderTemplatesPanel()
    {
        TemplatesPanel.Children.Clear();
        var cur = CurrentChannel();
        var curKey = cur != null ? Catalog.GetTemplate(cur.Template).Key : "";

        foreach (var tpl in Catalog.Templates)
        {
            var isAct = tpl.Key == curKey;
            var card = new Border
            {
                Width = 116,
                Margin = new Thickness(0, 0, 8, 8),
                Padding = new Thickness(6),
                CornerRadius = new CornerRadius(3),
                Background = Brush.Parse(isAct ? "#1E2D1D" : "#20252C"),
                BorderBrush = Brush.Parse(isAct ? "#58D04A" : "#2C333C"),
                BorderThickness = new Thickness(1),
                Cursor = new Cursor(StandardCursorType.Hand),
            };
            var mini = new Canvas { Width = 102, Height = 50, Background = Brush.Parse("#2D3238") };
            var palT = Catalog.DeriveTileColors(_accentHex);
            var miniBrush = new SolidColorBrush(Color.FromRgb(palT.R, palT.G, palT.B));
            foreach (var r in tpl.Slots)
            {
                var rect = new Border
                {
                    Width = Math.Max(2, r.W / tpl.ContainerW * 102 - 1),
                    Height = Math.Max(2, r.H / tpl.ContainerH * 50 - 1),
                    Background = miniBrush,
                    CornerRadius = new CornerRadius(1),
                };
                Canvas.SetLeft(rect, r.X / tpl.ContainerW * 102);
                Canvas.SetTop(rect, r.Y / tpl.ContainerH * 50);
                mini.Children.Add(rect);
            }
            card.Child = new StackPanel
            {
                Spacing = 3,
                Children =
                {
                    mini,
                    new TextBlock { Text = tpl.Name, FontSize = 11, FontWeight = FontWeight.SemiBold },
                    new TextBlock { Text = tpl.ShortLabel, FontSize = 10, Foreground = Brush.Parse("#98A2AE") },
                }
            };
            card.PointerPressed += (_, _) =>
            {
                var ch = CurrentChannel();
                if (ch == null) return;
                ch.Template = tpl.Uri;
                if (_selectedSlotIdx >= ch.Slots.Count)
                    _selectedSlotIdx = Math.Max(0, ch.Slots.Count - 1);
                RenderAll();
                RefreshCardPreview();
            };
            TemplatesPanel.Children.Add(card);
        }
    }

    private void RenderXboxScreen()
    {
        XboxCanvas.Children.Clear();

        // Top right badge
        var ver = new TextBlock
        {
            Text = "Metro360 • 2.0.17559.0",
            Foreground = new SolidColorBrush(Color.FromArgb(215, 255, 255, 255)),
            FontSize = 17,
            FontWeight = FontWeight.SemiBold,
        };
        Canvas.SetRight(ver, 72);
        Canvas.SetTop(ver, 30);
        XboxCanvas.Children.Add(ver);

        // Channel tabs
        var tabRow = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 40 };
        for (int i = 0; i < _model.Channels.Count; i++)
        {
            var idx = i;
            var ch = _model.Channels[i];
            var isAct = idx == _activeChannelIdx;
            var t = new TextBlock
            {
                Text = Catalog.ResolveDisplayText(string.IsNullOrWhiteSpace(ch.Description) ? ch.Id : ch.Description),
                FontSize = 34,
                FontWeight = isAct ? FontWeight.SemiBold : FontWeight.Light,
                Foreground = new SolidColorBrush(isAct ? Colors.White : Color.FromArgb(165, 255, 255, 255)),
                Cursor = new Cursor(StandardCursorType.Hand),
            };
            t.PointerPressed += (_, _) =>
            {
                _activeChannelIdx = idx;
                _selectedSlotIdx = 0;
                RenderAll();
            };
            tabRow.Children.Add(t);
        }
        Canvas.SetLeft(tabRow, 128);
        Canvas.SetTop(tabRow, 76);
        XboxCanvas.Children.Add(tabRow);

        // Active channel XUR8 tile grid (centered inside 1280x720)
        var cur = CurrentChannel();
        if (cur != null && cur.IsDefinitionChannel)
        {
            var palDef = Catalog.DeriveTileColors(_accentHex);
            StageTitle.Text = Loc.T(
                $"Встроенная вкладка: {cur.Description} ({cur.DefinitionPath})",
                $"Built-in tab: {cur.Description} ({cur.DefinitionPath})");
            var defCard = new Border
            {
                Width = 620,
                Height = 250,
                Background = new SolidColorBrush(Color.FromRgb(palDef.HeroR, palDef.HeroG, palDef.HeroB)),
                BorderBrush = new SolidColorBrush(Color.FromArgb(140, 255, 255, 255)),
                BorderThickness = new Thickness(1),
                Child = new StackPanel
                {
                    VerticalAlignment = VerticalAlignment.Center,
                    HorizontalAlignment = HorizontalAlignment.Center,
                    Spacing = 12,
                    Children =
                    {
                        new TextBlock { Text = cur.Description, FontSize = 42, FontWeight = FontWeight.Light, Foreground = Brushes.White, HorizontalAlignment = HorizontalAlignment.Center },
                        new TextBlock
                        {
                            Text = Loc.T("social — встроенная вкладка Xbox 360 (Аватар, Друзья, Вход/Выход)", "social — built-in Xbox 360 tab (Avatar, Friends, Sign In/Out)"),
                            FontSize = 18,
                            Foreground = new SolidColorBrush(Color.FromArgb(230, 255, 255, 255)),
                            TextWrapping = TextWrapping.Wrap,
                            HorizontalAlignment = HorizontalAlignment.Center,
                            TextAlignment = TextAlignment.Center,
                            Margin = new Thickness(24, 0),
                        },
                        new TextBlock { Text = cur.DefinitionPath, FontSize = 13, Foreground = new SolidColorBrush(Color.FromArgb(180, 255, 255, 255)), FontFamily = new FontFamily("Consolas"), HorizontalAlignment = HorizontalAlignment.Center },
                    }
                }
            };
            Canvas.SetLeft(defCard, (1280 - 620) / 2.0);
            Canvas.SetTop(defCard, 235);
            XboxCanvas.Children.Add(defCard);
        }
        else if (cur != null)
        {
            var tpl = Catalog.GetTemplate(cur.Template);
            StageTitle.Text = $"Предпросмотр: {Catalog.ResolveDisplayText(cur.Description)} — {tpl.Name} ({cur.Slots.Count}/{tpl.Slots.Count})";

            double maxW = 1040, maxH = 404;
            double scale = Math.Min(maxW / tpl.ContainerW, maxH / tpl.ContainerH);
            double gw = tpl.ContainerW * scale;
            double gh = tpl.ContainerH * scale;
            double gx = (1280 - gw) / 2;
            double gy = 166 + (maxH - gh) / 2;

            var pal = Catalog.DeriveTileColors(_accentHex);
            for (int i = 0; i < tpl.Slots.Count; i++)
            {
                var idx = i;
                var r = tpl.Slots[i];
                double rx = gx + r.X * scale;
                double ry = gy + r.Y * scale;
                double rw = r.W * scale;
                double rh = r.H * scale;

                if (idx < cur.Slots.Count)
                {
                    var sl = cur.Slots[idx];
                    bool isSel = idx == _selectedSlotIdx;
                    var tile = new Border
                    {
                        Width = rw,
                        Height = rh,
                        Background = !sl.Enabled
                            ? new SolidColorBrush(Color.Parse("#4E5650"))
                            : isSel
                                ? new LinearGradientBrush
                                {
                                    StartPoint = new RelativePoint(0, 0, RelativeUnit.Relative),
                                    EndPoint = new RelativePoint(0, 1, RelativeUnit.Relative),
                                    GradientStops =
                                    {
                                        new GradientStop(Color.FromRgb(pal.FocusTopR, pal.FocusTopG, pal.FocusTopB), 0),
                                        new GradientStop(Color.FromRgb(pal.DarkR, pal.DarkG, pal.DarkB), 1)
                                    }
                                }
                                : new LinearGradientBrush
                                {
                                    StartPoint = new RelativePoint(0, 0, RelativeUnit.Relative),
                                    EndPoint = new RelativePoint(0, 1, RelativeUnit.Relative),
                                    GradientStops =
                                    {
                                        new GradientStop(Color.FromRgb(pal.HeroR, pal.HeroG, pal.HeroB), 0),
                                        new GradientStop(Color.FromRgb(pal.R, pal.G, pal.B), 1)
                                    }
                                },
                        BorderBrush = isSel
                            ? new SolidColorBrush(Color.FromRgb(pal.SheenR, pal.SheenG, pal.SheenB))
                            : new SolidColorBrush(Color.FromArgb(140, pal.SheenR, pal.SheenG, pal.SheenB)),
                        BorderThickness = isSel ? new Thickness(3) : new Thickness(0, 1, 0, 0),
                        Cursor = new Cursor(StandardCursorType.Hand),
                    };

                    var grid = new Grid();
                    var icon = new PathIcon
                    {
                        Data = Geometry.Parse(Catalog.SvgPathForGlyph(Catalog.GlyphForSlot(sl))),
                        Foreground = Brushes.White,
                        Width = Math.Clamp(Math.Min(rw, rh) * 0.34, 28, 86),
                        Height = Math.Clamp(Math.Min(rw, rh) * 0.34, 28, 86),
                        Margin = new Thickness(0, 0, 0, 20),
                        HorizontalAlignment = HorizontalAlignment.Center,
                        VerticalAlignment = VerticalAlignment.Center,
                    };
                    grid.Children.Add(icon);

                    var num = new TextBlock
                    {
                        Text = (idx + 1).ToString(),
                        FontSize = 14,
                        FontWeight = FontWeight.Bold,
                        Foreground = new SolidColorBrush(Color.FromArgb(140, 255, 255, 255)),
                        Margin = new Thickness(10, 6, 0, 0),
                        HorizontalAlignment = HorizontalAlignment.Left,
                        VerticalAlignment = VerticalAlignment.Top,
                    };
                    grid.Children.Add(num);

                    var lbl = new TextBlock
                    {
                        Text = Catalog.ResolveDisplayText(string.IsNullOrWhiteSpace(sl.Description) ? sl.Name : sl.Description),
                        FontSize = Math.Clamp(rw * 0.082, 15, 24),
                        FontWeight = r.Hero ? FontWeight.SemiBold : FontWeight.Normal,
                        Foreground = Brushes.White,
                        Margin = new Thickness(12, 0, 12, 10),
                        HorizontalAlignment = HorizontalAlignment.Left,
                        VerticalAlignment = VerticalAlignment.Bottom,
                        TextTrimming = TextTrimming.CharacterEllipsis,
                    };
                    grid.Children.Add(lbl);

                    tile.Child = grid;
                    tile.PointerPressed += (_, _) =>
                    {
                        _selectedSlotIdx = idx;
                        RenderXboxScreen();
                        RenderInspector();
                    };
                    Canvas.SetLeft(tile, rx);
                    Canvas.SetTop(tile, ry);
                    tile.ZIndex = isSel ? 10 : 1;
                    XboxCanvas.Children.Add(tile);
                }
                else
                {
                    var empty = new Border
                    {
                        Width = rw,
                        Height = rh,
                        Background = new SolidColorBrush(Color.FromArgb(65, 40, 45, 50)),
                        BorderBrush = new SolidColorBrush(Color.FromArgb(140, 255, 255, 255)),
                        BorderThickness = new Thickness(2),
                        Cursor = new Cursor(StandardCursorType.Hand),
                        Child = new StackPanel
                        {
                            HorizontalAlignment = HorizontalAlignment.Center,
                            VerticalAlignment = VerticalAlignment.Center,
                            Children =
                            {
                                new TextBlock { Text = "+", FontSize = 38, Foreground = Brushes.White, HorizontalAlignment = HorizontalAlignment.Center },
                                new TextBlock { Text = $"Слот {idx + 1}", FontSize = 15, Foreground = Brushes.White, HorizontalAlignment = HorizontalAlignment.Center },
                            }
                        }
                    };
                    empty.PointerPressed += (_, _) => AddTileToCurrentChannel();
                    Canvas.SetLeft(empty, rx);
                    Canvas.SetTop(empty, ry);
                    XboxCanvas.Children.Add(empty);
                }
            }
        }

        // Bottom (A) Выбрать legend
        var footer = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 12 };
        footer.Children.Add(new Border
        {
            Width = 34, Height = 34, CornerRadius = new CornerRadius(17),
            Background = Brush.Parse("#36C428"),
            Child = new TextBlock { Text = "A", FontWeight = FontWeight.ExtraBold, FontSize = 19, Foreground = Brush.Parse("#0D2B0A"), HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center }
        });
        footer.Children.Add(new TextBlock
        {
            Text = Loc.T("Выбрать", "Select"),
            FontSize = 23,
            Foreground = Brushes.White,
            VerticalAlignment = VerticalAlignment.Center,
        });
        Canvas.SetLeft(footer, 96);
        Canvas.SetBottom(footer, 38);
        XboxCanvas.Children.Add(footer);
    }

    private void RenderInspector()
    {
        var ch = CurrentChannel();
        if (ch != null && ch.IsDefinitionChannel)
        {
            SlotBadge.Text = Loc.T("Встроенная", "Built-in");
            InspectorEmpty.Text = Loc.T(
                $"«{ch.Description}» — встроенная системная вкладка Xbox 360 ({ch.DefinitionPath}). Она автоматически сохраняется при применении макета.",
                $"\"{ch.Description}\" is a built-in Xbox 360 system tab ({ch.DefinitionPath}). It is preserved automatically when saving.");
            InspectorEmpty.IsVisible = true;
            InspectorForm.IsVisible = false;
            return;
        }
        var sl = CurrentSlot();
        if (ch == null || sl == null)
        {
            SlotBadge.Text = "Слот —";
            InspectorEmpty.IsVisible = true;
            InspectorForm.IsVisible = false;
            return;
        }

        SlotBadge.Text = $"Слот {_selectedSlotIdx + 1} / {Catalog.GetTemplate(ch.Template).Slots.Count}";
        InspectorEmpty.IsVisible = false;
        InspectorForm.IsVisible = true;

        _suppressEvents = true;
        SlotDescBox.Text = Catalog.ResolveDisplayText(sl.Description);
        SlotNameBox.Text = sl.Name;
        SlotDefPathBox.Text = sl.DefinitionPath;
        DefPathGroup.IsVisible = sl.IsDefinitionSlot;
        StandardSlotGroup.IsVisible = !sl.IsDefinitionSlot;
        SlotCmdBox.Text = sl.Cmd;
        SlotParamBox.Text = sl.Param;
        SlotParam2Box.Text = sl.Param2;
        SlotShallowBox.Text = sl.ShallowImg;
        SlotCtrlCheck.IsChecked = sl.ControllerRequired;
        SlotEnabledCheck.IsChecked = sl.Enabled;
        ActionCombo.SelectedIndex = -1;
        _suppressEvents = false;

        RenderIconPicker();
    }

    private void RenderIconPicker()
    {
        IconPickerPanel.Children.Clear();
        var sl = CurrentSlot();
        var q = (IconSearchBox.Text ?? "").Trim().ToLowerInvariant();
        var curIcon = (sl?.Icon ?? "").ToLowerInvariant();

        foreach (var ic in Catalog.Icons)
        {
            if (q.Length > 0 &&
                !ic.Label.Contains(q, StringComparison.OrdinalIgnoreCase) &&
                !ic.Path.Contains(q, StringComparison.OrdinalIgnoreCase) &&
                !ic.Category.Contains(q, StringComparison.OrdinalIgnoreCase))
                continue;

            var isAct = ic.Path.Equals(curIcon, StringComparison.OrdinalIgnoreCase);
            var btn = new Border
            {
                Width = 48,
                Height = 48,
                Margin = new Thickness(0, 0, 4, 4),
                CornerRadius = new CornerRadius(3),
                Background = Brush.Parse(isAct ? "#1D5E19" : "#191D22"),
                BorderBrush = Brush.Parse(isAct ? "#58D04A" : "#262D35"),
                BorderThickness = new Thickness(1),
                Cursor = new Cursor(StandardCursorType.Hand),
                Child = new PathIcon
                {
                    Data = Geometry.Parse(Catalog.SvgPathForGlyph(ic.Glyph)),
                    Foreground = Brushes.White,
                    Width = 22,
                    Height = 22,
                    HorizontalAlignment = HorizontalAlignment.Center,
                    VerticalAlignment = VerticalAlignment.Center,
                }
            };
            ToolTip.SetTip(btn, $"{ic.Label} ({ic.Path})");
            btn.PointerPressed += (_, _) =>
            {
                var s = CurrentSlot();
                if (s == null) return;
                s.Icon = ic.Path;
                s.ShallowImg = "";
                RenderXboxScreen();
                RenderInspector();
                RefreshCardPreview();
            };
            IconPickerPanel.Children.Add(btn);
        }
    }

    private void RefreshCardPreview()
    {
        try
        {
            var title = string.IsNullOrWhiteSpace(MetaTitleBox.Text) ? _presetTitle : MetaTitleBox.Text.Trim();
            var sub = (MetaSubBox.Text ?? "").Trim();
            var bytes = PreviewRenderer.RenderCardJpeg(_model, title, sub, 512, 92, Loc.Current, _accentHex);
            using var ms = new MemoryStream(bytes);
            CardPreviewImg.Source = new Bitmap(ms);
        }
        catch (Exception ex)
        {
            FooterStatus.Text = "Ошибка превью: " + ex.Message;
        }
    }

    private void SetXboxStatus(bool? ok, string text)
    {
        StatusText.Text = text;
        if (ok == true)
        {
            StatusDot.Fill = Brush.Parse("#58D04A");
            StatusPill.BorderBrush = Brush.Parse("#2F5B2D");
            StatusText.Foreground = Brush.Parse("#C7F0C2");
        }
        else if (ok == false)
        {
            StatusDot.Fill = Brush.Parse("#E05252");
            StatusPill.BorderBrush = Brush.Parse("#6E2E2E");
            StatusText.Foreground = Brush.Parse("#FFB3B3");
        }
        else
        {
            StatusDot.Fill = Brush.Parse("#D4961A");
            StatusPill.BorderBrush = Brush.Parse("#5E481B");
            StatusText.Foreground = Brush.Parse("#F5DCA0");
        }
    }

    // ---- UI Handlers ----

    private void OnChannelMetaChanged(object? sender, TextChangedEventArgs e)
    {
        if (_suppressEvents) return;
        var ch = CurrentChannel();
        if (ch == null) return;
        var oldId = ch.Id;
        if (!string.IsNullOrWhiteSpace(ChIdBox.Text)) ch.Id = ChIdBox.Text.Trim();
        ch.Description = ChDescBox.Text ?? "";
        if (_model.DefaultChannelId == oldId) _model.DefaultChannelId = ch.Id;
        RenderChannelsPanel();
        RenderXboxScreen();
    }

    private void OnChannelDefaultChanged(object? sender, RoutedEventArgs e)
    {
        if (_suppressEvents) return;
        var ch = CurrentChannel();
        if (ch != null && ChDefaultCheck.IsChecked == true)
        {
            _model.DefaultChannelId = ch.Id;
            RenderChannelsPanel();
            RefreshCardPreview();
        }
    }

    private void OnAddChannelClick(object? sender, RoutedEventArgs e)
    {
        var n = _model.Channels.Count + 1;
        _model.Channels.Add(new DashChannel { Id = $"TAB{n}", Description = $"вкладка {n}", Template = "epix://template6hd.xur" });
        _activeChannelIdx = _model.Channels.Count - 1;
        _selectedSlotIdx = 0;
        RenderAll();
        RefreshCardPreview();
    }

    private void OnDeleteChannelClick(object? sender, RoutedEventArgs e)
    {
        if (_model.Channels.Count <= 1) { FooterStatus.Text = "Нужна хотя бы одна вкладка"; return; }
        _model.Channels.RemoveAt(_activeChannelIdx);
        _activeChannelIdx = Math.Max(0, _activeChannelIdx - 1);
        _selectedSlotIdx = 0;
        _model.DefaultChannelId = _model.Channels[0].Id;
        RenderAll();
        RefreshCardPreview();
    }

    private void AddTileToCurrentChannel()
    {
        var ch = CurrentChannel();
        if (ch == null) return;
        var max = Catalog.GetTemplate(ch.Template).Slots.Count;
        if (ch.Slots.Count >= max) return;
        ch.Slots.Add(new DashSlot
        {
            Name = "Tile",
            Description = "Новая плитка",
            Icon = "common://ico_64x_Apps.png",
            Cmd = "EcNavToURI",
            Param = "applibrary:_LibraryType=apps;",
            Enabled = true,
        });
        _selectedSlotIdx = ch.Slots.Count - 1;
        RenderAll();
        RefreshCardPreview();
    }

    private void OnMoveLeftClick(object? sender, RoutedEventArgs e) => MoveSlot(-1);
    private void OnMoveRightClick(object? sender, RoutedEventArgs e) => MoveSlot(1);

    private void MoveSlot(int delta)
    {
        var ch = CurrentChannel();
        if (ch == null) return;
        int i = _selectedSlotIdx;
        int j = i + delta;
        if (j < 0 || j >= ch.Slots.Count) return;
        (ch.Slots[i], ch.Slots[j]) = (ch.Slots[j], ch.Slots[i]);
        _selectedSlotIdx = j;
        RenderXboxScreen();
        RenderInspector();
        RefreshCardPreview();
    }

    private void OnDeleteSlotClick(object? sender, RoutedEventArgs e)
    {
        var ch = CurrentChannel();
        if (ch == null || _selectedSlotIdx >= ch.Slots.Count) return;
        ch.Slots.RemoveAt(_selectedSlotIdx);
        _selectedSlotIdx = Math.Clamp(_selectedSlotIdx, 0, Math.Max(0, ch.Slots.Count - 1));
        RenderAll();
        RefreshCardPreview();
    }

    private static string MakeUniqueSlotName(DashChannel ch, string rawBase, DashSlot? exclude = null)
    {
        var baseName = string.IsNullOrWhiteSpace(rawBase) ? "Tile" : rawBase.Trim();
        var candidate = baseName;
        int n = 2;
        while (ch.Slots.Any(x => !ReferenceEquals(x, exclude) &&
                                 string.Equals(x.Name?.Trim(), candidate, StringComparison.OrdinalIgnoreCase)))
        {
            candidate = $"{baseName}_{n++}";
        }
        return candidate;
    }

    private void OnActionPresetSelected(object? sender, SelectionChangedEventArgs e)
    {
        if (_suppressEvents || ActionCombo.SelectedIndex < 0) return;
        var ch = CurrentChannel();
        var sl = CurrentSlot();
        if (ch == null || sl == null) return;
        var a = Catalog.Actions[ActionCombo.SelectedIndex];
        sl.DefinitionPath = a.IsDefinition ? a.DefinitionPath : "";
        sl.Cmd = a.IsDefinition ? "" : a.Cmd;
        sl.Param = a.IsDefinition ? "" : a.Param;
        sl.Param2 = a.IsDefinition ? "" : a.Param2;
        sl.Icon = a.Icon;
        sl.Description = a.DefaultDesc;
        sl.Name = MakeUniqueSlotName(ch, a.DefaultName, sl);
        sl.ShallowImg = "";
        sl.ControllerRequired = a.ControllerRequired;
        sl.Enabled = true;
        RenderAll();
        RefreshCardPreview();
    }

    private void OnSlotFieldChanged(object? sender, RoutedEventArgs e)
    {
        if (_suppressEvents) return;
        var sl = CurrentSlot();
        if (sl == null) return;
        sl.Description = SlotDescBox.Text ?? "";
        sl.Name = SlotNameBox.Text ?? "";
        sl.DefinitionPath = SlotDefPathBox.Text ?? "";
        sl.Cmd = SlotCmdBox.Text ?? "";
        sl.Param = SlotParamBox.Text ?? "";
        sl.Param2 = SlotParam2Box.Text ?? "";
        sl.ShallowImg = SlotShallowBox.Text ?? "";
        sl.ControllerRequired = SlotCtrlCheck.IsChecked == true;
        sl.Enabled = SlotEnabledCheck.IsChecked != false;
        RenderXboxScreen();
    }

    private void OnIconSearchChanged(object? sender, TextChangedEventArgs e) => RenderIconPicker();
    private void OnCardMetaChanged(object? sender, TextChangedEventArgs e) { if (!_suppressEvents) RefreshCardPreview(); }
    private void OnRefreshCardClick(object? sender, RoutedEventArgs e) => RefreshCardPreview();

    private void OnNewPresetClick(object? sender, RoutedEventArgs e)
    {
        _presetId = "custom_" + Random.Shared.Next(100, 999);
        _presetTitle = "Новый макет";
        _presetSubtitle = "Пользовательский пресет";
        _model = PresetStore.CreateDefaultModel("epix://template6hd.xur");
        _activeChannelIdx = 0;
        _selectedSlotIdx = 0;
        _suppressEvents = true;
        MetaTitleBox.Text = _presetTitle;
        MetaSubBox.Text = _presetSubtitle;
        _suppressEvents = false;
        FooterPreset.Text = $"Новый пресет: {_presetId}.xml (не сохранён)";
        RenderAll();
        RefreshCardPreview();
    }

    private void OnSavePresetClick(object? sender, RoutedEventArgs e)
    {
        var title = string.IsNullOrWhiteSpace(MetaTitleBox.Text) ? _presetTitle : MetaTitleBox.Text.Trim();
        var sub = (MetaSubBox.Text ?? "").Trim();
        var entry = _store.SavePreset(_presetId, title, sub, _model, true);
        _presetId = entry.Id;
        _presetTitle = entry.Title;
        _presetSubtitle = entry.Subtitle;
        FooterPreset.Text = $"Сохранено: {entry.Title} ({entry.File})";
        FooterStatus.Text = $"Пресет «{entry.Title}» сохранён + обновлён JPEG-превью ({entry.Preview})";
        RenderPresetsPanel();
        RefreshCardPreview();
    }

    private void DeletePresetById(string id)
    {
        try
        {
            _store.DeletePreset(id);
            var list = _store.LoadIndex();
            if (_presetId == id && list.Count > 0)
                LoadPreset(list[0].Id);
            else
                RenderPresetsPanel();
            FooterStatus.Text = $"Пресет «{id}» удалён";
        }
        catch (Exception ex)
        {
            FooterStatus.Text = "Ошибка удаления: " + ex.Message;
        }
    }

    private async void OnImportXmlClick(object? sender, RoutedEventArgs e)
    {
        var files = await StorageProvider.OpenFilePickerAsync(new FilePickerOpenOptions
        {
            Title = "Импорт dashhome.xml",
            AllowMultiple = false,
            FileTypeFilter = new[] { new FilePickerFileType("XML") { Patterns = new[] { "*.xml" } } }
        });
        if (files.Count == 0) return;
        try
        {
            var xml = await File.ReadAllTextAsync(files[0].Path.LocalPath);
            _model = LayoutXmlCodec.ParseDashHomeXml(xml);
            _activeChannelIdx = 0;
            _selectedSlotIdx = 0;
            RenderAll();
            RefreshCardPreview();
            FooterStatus.Text = $"Импортирован {files[0].Name}";
        }
        catch (Exception ex)
        {
            FooterStatus.Text = "Ошибка импорта XML: " + ex.Message;
        }
    }

    private async void OnExportXmlClick(object? sender, RoutedEventArgs e)
    {
        var file = await StorageProvider.SaveFilePickerAsync(new FilePickerSaveOptions
        {
            Title = "Экспорт dashhome.xml",
            SuggestedFileName = "dashhome.xml",
            DefaultExtension = "xml",
        });
        if (file == null) return;
        await File.WriteAllTextAsync(file.Path.LocalPath, LayoutXmlCodec.BuildDashHomeXml(_model));
        FooterStatus.Text = $"Сохранено в {file.Name}";
    }

    private async void OnExportUsbClick(object? sender, RoutedEventArgs e)
    {
        var folders = await StorageProvider.OpenFolderPickerAsync(new FolderPickerOpenOptions
        {
            Title = "Выбери папку (или флешку) для экспорта набора metro360",
            AllowMultiple = false,
        });
        if (folders.Count == 0) return;
        try
        {
            var target = Path.Combine(folders[0].Path.LocalPath, "Plugins", "metro360");
            Directory.CreateDirectory(Path.Combine(target, "layouts"));
            Directory.CreateDirectory(Path.Combine(target, "previews"));
            await File.WriteAllTextAsync(Path.Combine(target, "dashhome.xml"), LayoutXmlCodec.BuildDashHomeXml(_model));
            var list = _store.LoadIndex();
            await File.WriteAllTextAsync(Path.Combine(target, "layouts.xml"), LayoutXmlCodec.BuildLayoutsManifestXml(list));
            foreach (var p in list)
            {
                var sx = Path.Combine(_store.LayoutsDir, p.File);
                if (File.Exists(sx)) File.Copy(sx, Path.Combine(target, "layouts", p.File), true);
                var sj = Path.Combine(_store.PreviewsDir, p.Preview);
                if (File.Exists(sj)) File.Copy(sj, Path.Combine(target, "previews", p.Preview), true);
            }
            FooterStatus.Text = $"Экспортирован полный набор в {target}";
        }
        catch (Exception ex)
        {
            FooterStatus.Text = "Ошибка экспорта на USB: " + ex.Message;
        }
    }

    // ---- Zero-XBDM LayoutSync (TCP/UDP 36088) ----

    private string XboxHost => (HostBox.Text ?? "").Trim();

    private async void OnDiscoverClick(object? sender, RoutedEventArgs e)
    {
        SetXboxStatus(null, "поиск в сети...");
        try
        {
            var found = await _sync.DiscoverAsync(TimeSpan.FromSeconds(2.2));
            if (found.Count == 0)
            {
                SetXboxStatus(false, "Xbox не найден");
                FooterStatus.Text = "Консоль не ответила на UDP 36088 (проверь, что плагин metro360-redux запущен и ПК в одной сети)";
                return;
            }
            var c = found[0];
            HostBox.Text = c.Host;
            if (Catalog.TryParseHex(c.Accent, out var discHex))
            {
                SetAccentHex(discHex);
            }
            else
            {
                try
                {
                    var remoteAccent = await _sync.GetAccentAsync(c.Host);
                    SetAccentHex(remoteAccent);
                }
                catch { }
            }
            SetXboxStatus(true, $"{c.Host} • v{c.Version}");
            FooterStatus.Text = Loc.T(
                $"Найдено консолей: {found.Count}. Выбрана {c.Host}:{c.Port} (build {c.Build}, активный макет: {c.ActiveLayout}, акцент #{_accentHex})",
                $"Found consoles: {found.Count}. Selected {c.Host}:{c.Port} (build {c.Build}, active layout: {c.ActiveLayout}, accent #{_accentHex})");
        }
        catch (Exception ex)
        {
            SetXboxStatus(false, "ошибка поиска");
            FooterStatus.Text = "UDP discovery: " + ex.Message;
        }
    }

    private async void OnPingClick(object? sender, RoutedEventArgs e)
    {
        SetXboxStatus(null, Loc.T("проверка...", "checking..."));
        try
        {
            var info = await _sync.PingAsync(XboxHost);
            string accentMsg = "";
            try
            {
                var remoteAccent = await _sync.GetAccentAsync(XboxHost);
                SetAccentHex(remoteAccent);
                accentMsg = $", accent #{remoteAccent}";
            }
            catch { }
            SetXboxStatus(true, $"{info.Host} • {info.Build}");
            FooterStatus.Text = Loc.T(
                $"Подключено без XBDM: {info.Host}:{info.Port}, активный макет: {info.ActiveLayout}{accentMsg}",
                $"Connected without XBDM: {info.Host}:{info.Port}, active layout: {info.ActiveLayout}{accentMsg}");
        }
        catch (Exception ex)
        {
            SetXboxStatus(false, Loc.T("нет связи", "offline"));
            FooterStatus.Text = Loc.T("Ошибка связи: ", "Ping error: ") + ex.Message;
        }
    }

    private async void OnPullClick(object? sender, RoutedEventArgs e)
    {
        try
        {
            var xml = await _sync.GetHomeAsync(XboxHost);
            _model = LayoutXmlCodec.ParseDashHomeXml(xml);
            _activeChannelIdx = 0;
            _selectedSlotIdx = 0;
            string accentInfo;
            try
            {
                var remoteAccent = await _sync.GetAccentAsync(XboxHost);
                SetAccentHex(remoteAccent);
                accentInfo = $", accent #{_accentHex}";
            }
            catch (Exception aex)
            {
                accentInfo = Loc.T($" (цвет не считан: {aex.Message})", $" (accent read failed: {aex.Message})");
            }
            RenderAll();
            RefreshCardPreview();
            FooterStatus.Text = Loc.T(
                $"Считан текущий dashhome.xml с {XboxHost} ({xml.Length} Б){accentInfo}",
                $"Pulled dashhome.xml from {XboxHost} ({xml.Length} B){accentInfo}");
        }
        catch (Exception ex)
        {
            FooterStatus.Text = Loc.T("Ошибка чтения: ", "Pull error: ") + ex.Message;
        }
    }

    private async void OnApplyReloadClick(object? sender, RoutedEventArgs e)
    {
        try
        {
            try { await _sync.PutAccentAsync(XboxHost, _accentHex, reload: false); } catch { }
            var xml = LayoutXmlCodec.BuildDashHomeXml(_model);
            await _sync.PutHomeAsync(XboxHost, xml, reload: true);
            SetXboxStatus(true, Loc.T("применено!", "applied!"));
            FooterStatus.Text = Loc.T(
                $"Макет и цвет #{_accentHex} отправлены на {XboxHost} (порт 36088) — dash.xex перезагружается",
                $"Layout and accent #{_accentHex} sent to {XboxHost} (port 36088) — reloading dash.xex");
        }
        catch (Exception ex)
        {
            SetXboxStatus(false, Loc.T("ошибка отправки", "send error"));
            FooterStatus.Text = Loc.T("Ошибка применения: ", "Apply error: ") + ex.Message;
        }
    }

    private async void OnSyncPresetsClick(object? sender, RoutedEventArgs e)
    {
        try
        {
            var progress = new Progress<string>(msg => FooterStatus.Text = msg);
            await _sync.SyncPresetsAsync(XboxHost, _store, progress);
            SetXboxStatus(true, "пресеты ОК");
        }
        catch (Exception ex)
        {
            SetXboxStatus(false, "ошибка синхр.");
            FooterStatus.Text = "Ошибка синхронизации пресетов: " + ex.Message;
        }
    }

    // ---- Games & Apps Library + Online Cover Art Downloader ----

    private List<LibraryItem> CurrentLibList() => _workspaceMode == "app" ? _library.Apps : _library.Games;

    private LibraryItem? CurrentLibItem()
    {
        var list = CurrentLibList();
        if (_selectedLibIdx < 0 || _selectedLibIdx >= list.Count) return null;
        return list[_selectedLibIdx];
    }

    private void UpdateWorkspaceVisibility()
    {
        bool isLayout = _workspaceMode == "layout";
        LayoutWorkspace.IsVisible = isLayout;
        LibraryWorkspace.IsVisible = !isLayout;
        BtnModeLayout.Classes.Set("primary", isLayout);
        BtnModeGames.Classes.Set("primary", _workspaceMode == "game");
        BtnModeApps.Classes.Set("primary", _workspaceMode == "app");
        if (!isLayout)
        {
            LibHeaderTitle.Text = _workspaceMode == "game"
                ? Loc.T($"Библиотека игр ({_library.Games.Count})", $"Games Library ({_library.Games.Count})")
                : Loc.T($"Библиотека приложений ({_library.Apps.Count})", $"Apps Library ({_library.Apps.Count})");
            LibInspHeader.Text = _workspaceMode == "game"
                ? Loc.T("ИНСПЕКТОР ИГРЫ", "GAME INSPECTOR")
                : Loc.T("ИНСПЕКТОР ПРИЛОЖЕНИЯ", "APP INSPECTOR");
            RenderLibraryView();
        }
    }

    private void OnModeLayoutClick(object? sender, RoutedEventArgs e) { _workspaceMode = "layout"; UpdateWorkspaceVisibility(); RenderAll(); }
    private void OnModeGamesClick(object? sender, RoutedEventArgs e) { _workspaceMode = "game"; _selectedLibIdx = _library.Games.Count > 0 ? 0 : -1; UpdateWorkspaceVisibility(); }
    private void OnModeAppsClick(object? sender, RoutedEventArgs e) { _workspaceMode = "app"; _selectedLibIdx = _library.Apps.Count > 0 ? 0 : -1; UpdateWorkspaceVisibility(); }

    private void RenderLibraryView()
    {
        var list = CurrentLibList();
        LibCardsPanel.Children.Clear();
        LibEmptyHint.IsVisible = list.Count == 0;
        var pal = Catalog.DeriveTileColors(_accentHex);
        var accentBrush = new SolidColorBrush(Color.FromRgb(pal.R, pal.G, pal.B));
        var badgeBrush = new SolidColorBrush(Color.FromRgb(pal.BadgeR, pal.BadgeG, pal.BadgeB));

        for (int i = 0; i < list.Count; i++)
        {
            var idx = i;
            var it = list[i];
            bool isSel = idx == _selectedLibIdx;
            var card = new Border
            {
                Width = 166,
                Margin = new Thickness(0, 0, 12, 12),
                Padding = new Thickness(6),
                CornerRadius = new CornerRadius(4),
                Background = Brush.Parse(isSel ? "#222931" : "#191D22"),
                BorderBrush = isSel ? badgeBrush : Brush.Parse("#2C333C"),
                BorderThickness = new Thickness(isSel ? 2 : 1),
                Cursor = new Cursor(StandardCursorType.Hand),
            };

            Control thumb;
            bool isGameInsp = !string.Equals(it.Kind, "app", StringComparison.OrdinalIgnoreCase);
        LibCoverBorder.Width = isGameInsp ? 146 : 176;
        LibCoverBorder.Height = isGameInsp ? 200 : 176;

        var covBytes = _store.LoadCoverBytes(it.CoverFile);
            if (covBytes != null)
            {
                using var ms = new MemoryStream(covBytes);
                thumb = new Image { Source = new Bitmap(ms), Stretch = Stretch.UniformToFill };
            }
            else
            {
                thumb = new Grid
                {
                    Background = accentBrush,
                    Children =
                    {
                        new PathIcon
                        {
                            Data = Geometry.Parse(Catalog.SvgPathForGlyph(Catalog.GlyphForSlot(new DashSlot { Icon = it.IconPath }))),
                            Foreground = Brushes.White,
                            Width = 54,
                            Height = 54,
                            HorizontalAlignment = HorizontalAlignment.Center,
                            VerticalAlignment = VerticalAlignment.Center,
                        }
                    }
                };
            }

            bool isGameCard = !string.Equals(it.Kind, "app", StringComparison.OrdinalIgnoreCase);
            double thumbW = isGameCard ? 140 : 152;
            double thumbH = isGameCard ? 192 : 152;
            var stack = new StackPanel { Spacing = 6 };
            stack.Children.Add(new Border { Width = thumbW, Height = thumbH, HorizontalAlignment = HorizontalAlignment.Center, CornerRadius = new CornerRadius(3), ClipToBounds = true, Background = Brush.Parse("#0E1013"), Child = thumb });
            stack.Children.Add(new TextBlock { Text = string.IsNullOrWhiteSpace(it.Title) ? it.Id : it.Title, FontSize = 12, FontWeight = FontWeight.SemiBold, TextTrimming = TextTrimming.CharacterEllipsis });
            stack.Children.Add(new TextBlock { Text = string.IsNullOrWhiteSpace(it.TitleId) ? (_workspaceMode == "app" ? "APP / XEX" : "XEX") : it.TitleId, FontSize = 10, Foreground = Brush.Parse("#98A2AE"), FontFamily = new FontFamily("Consolas") });
            card.Child = stack;
            card.PointerPressed += (_, _) => { _selectedLibIdx = idx; RenderLibraryView(); };
            LibCardsPanel.Children.Add(card);
        }

        RenderLibInspector();
    }

    private void RenderLibInspector()
    {
        var it = CurrentLibItem();
        if (it == null)
        {
            LibInspEmpty.IsVisible = true;
            LibInspForm.IsVisible = false;
            return;
        }
        LibInspEmpty.IsVisible = false;
        LibInspForm.IsVisible = true;

        _suppressEvents = true;
        LibTitleBox.Text = it.Title;
        LibPathBox.Text = it.LaunchPath;
        LibTidBox.Text = it.TitleId;
        if (string.IsNullOrWhiteSpace(LibSearchBox.Text) || LibSearchBox.Tag as string != it.Id)
        {
            LibSearchBox.Text = it.Title;
            LibSearchBox.Tag = it.Id;
        }
        _suppressEvents = false;

        bool isGameInsp = !string.Equals(it.Kind, "app", StringComparison.OrdinalIgnoreCase);
        LibCoverBorder.Width = isGameInsp ? 146 : 176;
        LibCoverBorder.Height = isGameInsp ? 200 : 176;

        var covBytes = _store.LoadCoverBytes(it.CoverFile);
        if (covBytes != null)
        {
            using var ms = new MemoryStream(covBytes);
            LibCoverImg.Source = new Bitmap(ms);
        }
        else
        {
            LibCoverImg.Source = null;
        }
    }

    private void OnLibFieldChanged(object? sender, TextChangedEventArgs e)
    {
        if (_suppressEvents) return;
        var it = CurrentLibItem();
        if (it == null) return;
        it.Title = LibTitleBox.Text ?? "";
        it.LaunchPath = LibPathBox.Text ?? "";
        it.TitleId = (LibTidBox.Text ?? "").Trim().ToUpperInvariant();
        _store.SaveLibrary(_library);
        RenderLibraryView();
    }

    private async void OnLibPullClick(object? sender, RoutedEventArgs e)
    {
        try
        {
            FooterStatus.Text = Loc.T("Чтение library.json с Xbox 360...", "Pulling library.json from Xbox 360...");
            var json = await _sync.GetLibraryJsonAsync(XboxHost);
            var pulled = System.Text.Json.JsonSerializer.Deserialize<LibraryCollection>(json, new System.Text.Json.JsonSerializerOptions
            {
                PropertyNameCaseInsensitive = true
            });
            if (pulled == null)
                throw new InvalidOperationException("Invalid library.json");
            _library = pulled;
            _store.SaveLibrary(_library);

            var allCovers = _library.Games.Concat(_library.Apps)
                .Select(x => x.CoverFile)
                .Where(c => !string.IsNullOrWhiteSpace(c))
                .Distinct(StringComparer.OrdinalIgnoreCase)
                .ToList();
            int dl = 0;
            foreach (var cov in allCovers)
            {
                var localPath = Path.Combine(_store.CoversDir, cov);
                if (File.Exists(localPath)) continue;
                try
                {
                    var bytes = await _sync.GetCoverBytesAsync(XboxHost, cov);
                    if (bytes != null && bytes.Length > 0)
                    {
                        Directory.CreateDirectory(_store.CoversDir);
                        await File.WriteAllBytesAsync(localPath, bytes);
                        dl++;
                    }
                }
                catch { }
            }
            try
            {
                var remoteAccent = await _sync.GetAccentAsync(XboxHost);
                SetAccentHex(remoteAccent);
            }
            catch { }

            var list = CurrentLibList();
            _selectedLibIdx = list.Count > 0 ? 0 : -1;
            UpdateWorkspaceVisibility();
            SetXboxStatus(true, Loc.T("библиотека ОК", "library OK"));
            FooterStatus.Text = Loc.T(
                $"Считано с Xbox: игр {_library.Games.Count}, приложений {_library.Apps.Count}, докачано обложек {dl}",
                $"Pulled from Xbox: {_library.Games.Count} games, {_library.Apps.Count} apps, downloaded {dl} covers");
        }
        catch (Exception ex)
        {
            FooterStatus.Text = Loc.T("Ошибка чтения библиотеки: ", "Library pull error: ") + ex.Message;
        }
    }

    private void OnLibClearCoverClick(object? sender, RoutedEventArgs e)
    {
        var it = CurrentLibItem();
        if (it == null) return;
        it.CoverFile = "";
        _store.SaveLibrary(_library);
        RenderLibraryView();
        FooterStatus.Text = Loc.T("Обложка убрана (будет нативная иконка).", "Cover cleared (native icon will be used).");
    }

    private async void OnLibAddClick(object? sender, RoutedEventArgs e)
    {
        var kind = _workspaceMode == "app" ? "app" : "game";
        var isGame = kind == "game";

        var titleBox = new TextBox
        {
            Watermark = isGame ? Loc.T("Например: Halo Reach", "e.g. Halo Reach") : Loc.T("Например: Aurora", "e.g. Aurora"),
        };
        var pathBox = new TextBox
        {
            Text = isGame ? @"hdd1:\Games\MyGame\default.xex" : @"hdd1:\Apps\MyApp\default.xex",
            FontFamily = new FontFamily("Consolas"),
        };
        var tidBox = new TextBox
        {
            Watermark = "4D5307F1",
            FontFamily = new FontFamily("Consolas"),
        };
        var autoCoverChk = new CheckBox
        {
            Content = Loc.T("Сразу найти и скачать обложку", "Search & download cover right away"),
            IsChecked = isGame,
            FontSize = 12,
        };
        var pickCombo = new ComboBox
        {
            HorizontalAlignment = HorizontalAlignment.Stretch,
            IsVisible = false,
        };
        var scanStatus = new TextBlock
        {
            Text = "",
            FontSize = 11,
            Foreground = Brush.Parse("#98A2AE"),
            TextWrapping = TextWrapping.Wrap,
        };
        var pickBtn = new Button
        {
            Content = Loc.T("Выбрать с Xbox", "Pick from Xbox"),
        };

        var scannedEntries = new List<ScannedMediaEntry>();
        pickBtn.Click += async (_, _) =>
        {
            pickBtn.IsEnabled = false;
            scanStatus.Text = Loc.T("Сканирование Xbox 360...", "Scanning Xbox 360...");
            try
            {
                scannedEntries = await _sync.ScanMediaAsync(XboxHost);
                var filtered = scannedEntries
                    .Where(x => string.Equals(x.Kind, kind, StringComparison.OrdinalIgnoreCase))
                    .ToList();
                if (filtered.Count == 0) filtered = scannedEntries;
                scannedEntries = filtered;
                pickCombo.ItemsSource = scannedEntries
                    .Select(x => string.IsNullOrWhiteSpace(x.TitleId) ? $"{x.Title}  ({x.LaunchPath})" : $"{x.Title} [{x.TitleId}]")
                    .ToList();
                pickCombo.IsVisible = scannedEntries.Count > 0;
                scanStatus.Text = scannedEntries.Count > 0
                    ? Loc.T($"Найдено: {scannedEntries.Count} (выбери из списка ниже)", $"Found: {scannedEntries.Count} (pick from list below)")
                    : Loc.T("Ничего не найдено.", "Nothing found.");
            }
            catch (Exception ex)
            {
                scanStatus.Text = Loc.T("Ошибка сканирования: ", "Scan error: ") + ex.Message;
            }
            finally
            {
                pickBtn.IsEnabled = true;
            }
        };
        pickCombo.SelectionChanged += (_, _) =>
        {
            if (pickCombo.SelectedIndex >= 0 && pickCombo.SelectedIndex < scannedEntries.Count)
            {
                var sel = scannedEntries[pickCombo.SelectedIndex];
                titleBox.Text = sel.Title;
                pathBox.Text = sel.LaunchPath;
                tidBox.Text = sel.TitleId;
            }
        };

        var okBtn = new Button { Content = Loc.T("Добавить", "Add"), Classes = { "primary" }, MinWidth = 110, HorizontalContentAlignment = HorizontalAlignment.Center };
        var cancelBtn = new Button { Content = Loc.T("Отмена", "Cancel"), MinWidth = 100, HorizontalContentAlignment = HorizontalAlignment.Center };

        var dlg = new Window
        {
            Title = isGame ? Loc.T("Добавить игру", "Add Game") : Loc.T("Добавить приложение", "Add App"),
            Width = 520,
            SizeToContent = SizeToContent.Height,
            CanResize = false,
            WindowStartupLocation = WindowStartupLocation.CenterOwner,
            Background = Brush.Parse("#191D22"),
            Foreground = Brush.Parse("#ECEFF3"),
        };

        LibraryItem? created = null;
        bool wantAutoCover = false;
        okBtn.Click += (_, _) =>
        {
            var t = (titleBox.Text ?? "").Trim();
            var p = (pathBox.Text ?? "").Trim();
            if (string.IsNullOrWhiteSpace(t) && string.IsNullOrWhiteSpace(p))
            {
                scanStatus.Text = Loc.T("Укажи название или путь запуска.", "Enter a title or launch path.");
                return;
            }
            if (string.IsNullOrWhiteSpace(t))
            {
                t = Path.GetFileNameWithoutExtension(p);
                if (string.Equals(t, "default", StringComparison.OrdinalIgnoreCase))
                    t = Path.GetFileName(Path.GetDirectoryName(p) ?? "") ?? "Custom";
            }
            var baseId = LayoutXmlCodec.SanitizePresetId(t);
            if (string.IsNullOrWhiteSpace(baseId)) baseId = kind;
            var id = baseId;
            int suf = 2;
            while (_library.Games.Concat(_library.Apps).Any(x => x.Id.Equals(id, StringComparison.OrdinalIgnoreCase)))
                id = $"{baseId}_{suf++}";

            created = new LibraryItem
            {
                Id = id,
                Kind = kind,
                Title = t,
                LaunchPath = p,
                TitleId = (tidBox.Text ?? "").Trim().ToUpperInvariant(),
                IconPath = isGame ? "common://ico_64x_controller.png" : "common://ico_64x_Apps.png",
            };
            wantAutoCover = autoCoverChk.IsChecked == true;
            dlg.Close();
        };
        cancelBtn.Click += (_, _) => dlg.Close();

        var pathGrid = new Grid { ColumnDefinitions = new ColumnDefinitions("*,Auto") };
        Grid.SetColumn(pathBox, 0);
        Grid.SetColumn(pickBtn, 1);
        pickBtn.Margin = new Thickness(8, 0, 0, 0);
        pathGrid.Children.Add(pathBox);
        pathGrid.Children.Add(pickBtn);

        var btnRow = new StackPanel
        {
            Orientation = Orientation.Horizontal,
            HorizontalAlignment = HorizontalAlignment.Right,
            Spacing = 8,
            Margin = new Thickness(0, 10, 0, 0),
            Children = { cancelBtn, okBtn },
        };

        dlg.Content = new Border
        {
            Padding = new Thickness(18),
            Child = new StackPanel
            {
                Spacing = 6,
                Children =
                {
                    new TextBlock { Text = Loc.T("Название", "Title"), FontSize = 11, Foreground = Brush.Parse("#98A2AE") },
                    titleBox,
                    new TextBlock { Text = Loc.T("Путь запуска (.xex или @stfs:...)", "Launch path (.xex or @stfs:...)"), FontSize = 11, Foreground = Brush.Parse("#98A2AE"), Margin = new Thickness(0, 6, 0, 0) },
                    pathGrid,
                    pickCombo,
                    scanStatus,
                    new TextBlock { Text = Loc.T("TitleID (8 hex, необязательно — для точного поиска обложки)", "TitleID (8 hex, optional — for exact cover lookup)"), FontSize = 11, Foreground = Brush.Parse("#98A2AE"), Margin = new Thickness(0, 4, 0, 0) },
                    tidBox,
                    autoCoverChk,
                    btnRow,
                }
            }
        };

        await dlg.ShowDialog(this);
        if (created == null) return;

        var list = CurrentLibList();
        list.Add(created);
        _selectedLibIdx = list.Count - 1;
        _store.SaveLibrary(_library);
        UpdateWorkspaceVisibility();

        if (wantAutoCover)
        {
            FooterStatus.Text = Loc.T($"Поиск обложки для {created.Title}...", $"Searching cover for {created.Title}...");
            try
            {
                var found = await _covers.SearchCoversAsync(created.Title, created.TitleId, created.Kind);
                var best = found.FirstOrDefault();
                if (best != null)
                {
                    var jpg = await _covers.DownloadAndFormatTileCoverAsync(best.ImageUrl, best.IsFullWraparound, _accentHex, kind: created.Kind);
                    created.CoverFile = _store.SaveCoverBytes(created.Id, jpg);
                    if (string.IsNullOrWhiteSpace(created.TitleId) && !string.IsNullOrWhiteSpace(best.TitleId))
                        created.TitleId = best.TitleId;
                    _store.SaveLibrary(_library);
                    RenderLibraryView();
                    FooterStatus.Text = Loc.T($"Добавлено + обложка: {created.Title} ({created.CoverFile})", $"Added + cover: {created.Title} ({created.CoverFile})");
                }
                else
                {
                    FooterStatus.Text = Loc.T($"Добавлено: {created.Title} (обложка не найдена)", $"Added: {created.Title} (cover not found)");
                }
            }
            catch (Exception ex)
            {
                FooterStatus.Text = Loc.T($"Добавлено: {created.Title} (ошибка обложки: {ex.Message})", $"Added: {created.Title} (cover error: {ex.Message})");
            }
        }
        else
        {
            FooterStatus.Text = Loc.T($"Добавлено: {created.Title}", $"Added: {created.Title}");
        }
    }

    private void OnLibDeleteClick(object? sender, RoutedEventArgs e)
    {
        var list = CurrentLibList();
        if (_selectedLibIdx < 0 || _selectedLibIdx >= list.Count) return;
        list.RemoveAt(_selectedLibIdx);
        _selectedLibIdx = list.Count == 0 ? -1 : Math.Clamp(_selectedLibIdx, 0, list.Count - 1);
        _store.SaveLibrary(_library);
        UpdateWorkspaceVisibility();
    }

    private void OnLibPinToDashClick(object? sender, RoutedEventArgs e)
    {
        var it = CurrentLibItem();
        var ch = CurrentChannel();
        if (it == null || ch == null) return;
        var max = Catalog.GetTemplate(ch.Template).Slots.Count;
        if (ch.Slots.Count >= max)
        {
            FooterStatus.Text = Loc.T("На текущей вкладке дашборда нет свободных слотов", "No free slots on current dashboard tab");
            return;
        }
        ch.Slots.Add(new DashSlot
        {
            Name = MakeUniqueSlotName(ch, string.IsNullOrWhiteSpace(it.Id) ? LayoutXmlCodec.SanitizePresetId(it.Title) : it.Id),
            Description = it.Title,
            Icon = it.IconPath,
            ShallowImg = string.IsNullOrWhiteSpace(it.CoverFile) ? "" : $"epix://metro360_covers/{it.CoverFile}",
            Cmd = "EcLaunchLocalTitle",
            Param = it.LaunchPath,
            Enabled = true,
        });
        _selectedSlotIdx = ch.Slots.Count - 1;
        _workspaceMode = "layout";
        UpdateWorkspaceVisibility();
        RenderAll();
        RefreshCardPreview();
        FooterStatus.Text = Loc.T($"Закреплено на вкладке «{ch.Description}»: {it.Title}", $"Pinned to \"{ch.Description}\": {it.Title}");
    }

    private async void OnLibScanClick(object? sender, RoutedEventArgs e)
    {
        try
        {
            FooterStatus.Text = Loc.T("Сканирование игр и приложений на Xbox 360...", "Scanning games and apps on Xbox 360...");
            try
            {
                var remoteAccent = await _sync.GetAccentAsync(XboxHost);
                SetAccentHex(remoteAccent);
            }
            catch { }
            var scanned = await _sync.ScanMediaAsync(XboxHost);
            int added = 0;
            foreach (var sm in scanned)
            {
                var target = sm.Kind.Equals("app", StringComparison.OrdinalIgnoreCase) ? _library.Apps : _library.Games;
                if (target.Any(x => x.LaunchPath.Equals(sm.LaunchPath, StringComparison.OrdinalIgnoreCase)))
                    continue;
                var idBase = LayoutXmlCodec.SanitizePresetId(string.IsNullOrWhiteSpace(sm.Title) ? sm.TitleId : sm.Title);
                if (string.IsNullOrWhiteSpace(idBase)) idBase = "item";
                var id = idBase;
                int n = 2;
                while (_library.Games.Concat(_library.Apps).Any(x => x.Id.Equals(id, StringComparison.OrdinalIgnoreCase)))
                    id = $"{idBase}_{n++}";

                target.Add(new LibraryItem
                {
                    Id = id,
                    Kind = sm.Kind.Equals("app", StringComparison.OrdinalIgnoreCase) ? "app" : "game",
                    Title = sm.Title,
                    LaunchPath = sm.LaunchPath,
                    TitleId = sm.TitleId,
                    IconPath = sm.Kind.Equals("app", StringComparison.OrdinalIgnoreCase)
                        ? "common://ico_64x_Apps.png"
                        : "common://ico_64x_controller.png",
                });
                added++;
            }
            _store.SaveLibrary(_library);
            if (_selectedLibIdx < 0 && CurrentLibList().Count > 0) _selectedLibIdx = 0;
            UpdateWorkspaceVisibility();
            FooterStatus.Text = Loc.T(
                $"Найдено на Xbox: {scanned.Count}, добавлено новых: {added}",
                $"Scanned on Xbox: {scanned.Count}, added new: {added}");
        }
        catch (Exception ex)
        {
            FooterStatus.Text = Loc.T("Ошибка сканирования: ", "Scan error: ") + ex.Message;
        }
    }

    private async void OnLibSearchCoverClick(object? sender, RoutedEventArgs e)
    {
        var it = CurrentLibItem();
        if (it == null) return;
        var q = (LibSearchBox.Text ?? it.Title).Trim();
        LibSearchStatus.Text = Loc.T("Поиск в Xbox CDN / XboxUnity / Steam...", "Searching Xbox CDN / XboxUnity / Steam...");
        LibSearchResultsPanel.Children.Clear();

        try
        {
            var results = await _covers.SearchCoversAsync(q, it.TitleId, it.Kind);
            LibSearchStatus.Text = results.Count == 0
                ? Loc.T("Обложки не найдены — попробуй другое название или TitleID.", "No covers found — try another title or TitleID.")
                : Loc.T($"Найдено вариантов: {results.Count} (кликни, чтобы скачать)", $"Found {results.Count} options (click to download)");

            foreach (var res in results.Take(12))
            {
                var card = new Border
                {
                    Width = 104,
                    Margin = new Thickness(0, 0, 6, 6),
                    Padding = new Thickness(4),
                    CornerRadius = new CornerRadius(3),
                    Background = Brush.Parse("#20252C"),
                    BorderBrush = Brush.Parse("#2C333C"),
                    BorderThickness = new Thickness(1),
                    Cursor = new Cursor(StandardCursorType.Hand),
                };
                var imgCtrl = new Image { Height = 92, Stretch = Stretch.Uniform };
                var st = new StackPanel
                {
                    Spacing = 2,
                    Children =
                    {
                        imgCtrl,
                        new TextBlock { Text = res.Source, FontSize = 9, Foreground = Brush.Parse("#7FD96B"), FontWeight = FontWeight.Bold },
                        new TextBlock { Text = res.Title, FontSize = 9, TextTrimming = TextTrimming.CharacterEllipsis },
                    }
                };
                card.Child = st;
                ToolTip.SetTip(card, $"{res.Source}: {res.Title} ({res.Subtitle})");
                var captured = res;
                card.PointerPressed += async (_, _) =>
                {
                    try
                    {
                        var sizeLabel = it.Kind == "app" ? "512×512" : "438×600";
                        LibSearchStatus.Text = Loc.T($"Скачивание и обработка {sizeLabel}...", $"Downloading & formatting {sizeLabel}...");
                        var jpg = await _covers.DownloadAndFormatTileCoverAsync(captured.ImageUrl, captured.IsFullWraparound, _accentHex, kind: it.Kind);
                        it.CoverFile = _store.SaveCoverBytes(it.Id, jpg);
                        if (string.IsNullOrWhiteSpace(it.TitleId) && !string.IsNullOrWhiteSpace(captured.TitleId))
                            it.TitleId = captured.TitleId;
                        _store.SaveLibrary(_library);
                        RenderLibraryView();
                        LibSearchStatus.Text = Loc.T($"Обложка сохранена ({it.CoverFile})!", $"Cover saved ({it.CoverFile})!");
                    }
                    catch (Exception ex)
                    {
                        LibSearchStatus.Text = Loc.T("Ошибка загрузки: ", "Download error: ") + ex.Message;
                    }
                };
                LibSearchResultsPanel.Children.Add(card);

                // Load preview thumbnail asynchronously without blocking UI
                _ = LoadThumbAsync(captured.ImageUrl, imgCtrl);
            }
        }
        catch (Exception ex)
        {
            LibSearchStatus.Text = Loc.T("Ошибка поиска: ", "Search error: ") + ex.Message;
        }
    }

    private async Task LoadThumbAsync(string url, Image target)
    {
        try
        {
            var bytes = await _covers.DownloadBytesAsync(url);
            using var ms = new MemoryStream(bytes);
            target.Source = new Bitmap(ms);
        }
        catch { }
    }

    private async void OnLibFetchAllCoversClick(object? sender, RoutedEventArgs e)
    {
        var list = CurrentLibList();
        int done = 0, skipped = 0;
        foreach (var it in list)
        {
            if (!string.IsNullOrWhiteSpace(it.CoverFile) && File.Exists(Path.Combine(_store.CoversDir, it.CoverFile)))
            {
                skipped++;
                continue;
            }
            FooterStatus.Text = Loc.T($"Поиск обложки: {it.Title}...", $"Fetching cover: {it.Title}...");
            try
            {
                var found = await _covers.SearchCoversAsync(it.Title, it.TitleId, it.Kind);
                var best = found.FirstOrDefault();
                if (best != null)
                {
                    var jpg = await _covers.DownloadAndFormatTileCoverAsync(best.ImageUrl, best.IsFullWraparound, _accentHex, kind: it.Kind);
                    it.CoverFile = _store.SaveCoverBytes(it.Id, jpg);
                    if (string.IsNullOrWhiteSpace(it.TitleId) && !string.IsNullOrWhiteSpace(best.TitleId))
                        it.TitleId = best.TitleId;
                    done++;
                }
            }
            catch { }
        }
        _store.SaveLibrary(_library);
        RenderLibraryView();
        FooterStatus.Text = Loc.T(
            $"Обложки готовы: скачано/создано {done}, уже было {skipped}",
            $"Covers ready: fetched/generated {done}, existing {skipped}");
    }

    private async void OnLibLocalImageClick(object? sender, RoutedEventArgs e)
    {
        var it = CurrentLibItem();
        if (it == null) return;
        var files = await StorageProvider.OpenFilePickerAsync(new FilePickerOpenOptions
        {
            Title = Loc.T("Выбрать картинку обложки", "Pick cover image"),
            AllowMultiple = false,
            FileTypeFilter = new[] { new FilePickerFileType("Images") { Patterns = new[] { "*.jpg", "*.jpeg", "*.png", "*.webp", "*.bmp" } } }
        });
        if (files.Count == 0) return;
        try
        {
            var raw = await File.ReadAllBytesAsync(files[0].Path.LocalPath);
            var jpg = CoverSearchService.FormatImageAsTileCover(raw, cropXboxFrontCover: false, _accentHex, kind: it.Kind);
            it.CoverFile = _store.SaveCoverBytes(it.Id, jpg);
            _store.SaveLibrary(_library);
            RenderLibraryView();
            FooterStatus.Text = Loc.T($"Обложка загружена с ПК: {it.CoverFile}", $"Local cover saved: {it.CoverFile}");
        }
        catch (Exception ex)
        {
            FooterStatus.Text = Loc.T("Ошибка картинки: ", "Image error: ") + ex.Message;
        }
    }

    private void OnLibIconTileClick(object? sender, RoutedEventArgs e)
    {
        var it = CurrentLibItem();
        if (it == null) return;
        var glyph = Catalog.GlyphForSlot(new DashSlot { Icon = it.IconPath });
        var jpg = CoverSearchService.RenderIconTileJpeg(it.Title, glyph, _accentHex);
        it.CoverFile = _store.SaveCoverBytes(it.Id, jpg);
        _store.SaveLibrary(_library);
        RenderLibraryView();
        FooterStatus.Text = Loc.T($"Сгенерирована Metro-плитка: {it.CoverFile}", $"Generated Metro tile: {it.CoverFile}");
    }

    private async void OnLibSyncClick(object? sender, RoutedEventArgs e)
    {
        try
        {
            var progress = new Progress<string>(msg => FooterStatus.Text = msg);
            await _sync.SyncLibraryAsync(XboxHost, _store, _library, progress);
            SetXboxStatus(true, Loc.T("библиотека ОК", "library OK"));
        }
        catch (Exception ex)
        {
            SetXboxStatus(false, Loc.T("ошибка библ.", "lib error"));
            FooterStatus.Text = Loc.T("Ошибка синхронизации библиотеки: ", "Library sync error: ") + ex.Message;
        }
    }
}
