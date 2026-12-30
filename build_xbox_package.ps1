param(
    [switch]$SkipBuild,
    [string]$OutDir = ''
)

$ErrorActionPreference = 'Stop'

$repoRoot = $PSScriptRoot
if (-not $OutDir) {
    $OutDir = Join-Path $repoRoot 'dist'
}

# Load XEDK and VS100COMNTOOLS from Machine environment if not yet visible in this shell.
foreach ($var in @('XEDK', 'VS100COMNTOOLS')) {
    if (-not [Environment]::GetEnvironmentVariable($var, 'Process')) {
        $val = [Environment]::GetEnvironmentVariable($var, 'Machine')
        if ($val) {
            [Environment]::SetEnvironmentVariable($var, $val, 'Process')
        } elseif (-not $SkipBuild) {
            throw "$var environment variable is not set."
        }
    }
}

$pluginXex = Join-Path $repoRoot 'plugin\Build\metro360-redux.xex'
$editorXex = Join-Path $repoRoot 'editor_app\Build\MetroLayoutEditor.xex'

if (-not $SkipBuild) {
    Write-Host '=== Building plugin (metro360-redux.xex) ==='
    & (Join-Path $repoRoot 'plugin\build.ps1')
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    Write-Host '=== Building on-console editor (MetroLayoutEditor.xex) ==='
    & (Join-Path $repoRoot 'editor_app\build.ps1')
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

foreach ($req in @($pluginXex, $editorXex)) {
    if (-not (Test-Path $req)) {
        throw "Required build output missing: $req"
    }
}

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$stageRoot = Join-Path $OutDir '_stage_xbox360'
if (Test-Path $stageRoot) { Remove-Item -Recurse -Force $stageRoot }

$stagePlugins  = Join-Path $stageRoot 'Plugins'
$stageMetro    = Join-Path $stagePlugins 'metro360'
$stageLayouts  = Join-Path $stageMetro 'layouts'
$stagePreviews = Join-Path $stageMetro 'previews'
$stageEditor   = Join-Path $stageMetro 'editor'

foreach ($d in @($stagePlugins, $stageMetro, $stageLayouts, $stagePreviews, $stageEditor)) {
    New-Item -ItemType Directory -Force -Path $d | Out-Null
}

# Plugin & on-console editor binaries
Copy-Item -Path $pluginXex -Destination (Join-Path $stagePlugins 'metro360-redux.xex') -Force
Copy-Item -Path $editorXex -Destination (Join-Path $stageEditor  'MetroLayoutEditor.xex') -Force

# Clean runtime XML assets (explicitly excluding accent.txt, library.json, covers/)
$pluginAssets = Join-Path $repoRoot 'plugin\assets'
foreach ($xmlName in @('dashhome.xml', 'layouts.xml', 'layouts_en.xml', 'store.xml', 'store_en.xml')) {
    $src = Join-Path $pluginAssets $xmlName
    if (Test-Path $src) {
        Copy-Item -Path $src -Destination (Join-Path $stageMetro $xmlName) -Force
    }
}

# Layout presets
Get-ChildItem -Path (Join-Path $pluginAssets 'layouts') -File | Where-Object {
    $_.Extension -eq '.xml' -or $_.Name -eq 'presets.json'
} | ForEach-Object {
    Copy-Item -Path $_.FullName -Destination (Join-Path $stageLayouts $_.Name) -Force
}

# Preview JPEGs
Get-ChildItem -Path (Join-Path $pluginAssets 'previews') -Filter '*.jpg' -File | ForEach-Object {
    Copy-Item -Path $_.FullName -Destination (Join-Path $stagePreviews $_.Name) -Force
}

# Editor fonts & icons
$editorAssets = Join-Path $repoRoot 'editor_app\assets'
foreach ($fontName in @('font.ttf', 'font_bold.ttf', 'icons.ttf')) {
    $src = Join-Path $editorAssets $fontName
    if (-not (Test-Path $src)) {
        throw "Required editor asset missing: $src"
    }
    Copy-Item -Path $src -Destination (Join-Path $stageEditor $fontName) -Force
}

# Install instructions
$installTxt = @"
metro360-redux — Xbox 360 Installation
======================================

1. Copy the `Plugins` folder from this archive to the root of your console HDD:
   Hdd1:\Plugins\metro360-redux.xex
   Hdd1:\Plugins\metro360\...

2. Add the plugin to Hdd1:\launch.ini under [Plugins]:
   [Plugins]
   plugin1 = Hdd1:\Plugins\metro360-redux.xex

3. Reboot the console (or launch via DashLaunch).

Note:
- Personal runtime files (accent.txt, library.json, covers/) are NOT included.
- You can manage layouts, accent colors, games, apps, and covers much more easily
  with Metro360 Studio on PC (TCP/UDP 36088, no XBDM required).
"@
[System.IO.File]::WriteAllText((Join-Path $stageRoot 'README_INSTALL.txt'), $installTxt, (New-Object System.Text.UTF8Encoding($false)))

# Build ZIP with forward-slash entry paths for cross-platform compatibility
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem

$zipPath = Join-Path $OutDir 'metro360-redux-xbox360.zip'
if (Test-Path $zipPath) { Remove-Item -Force $zipPath }

$srcFull = (Resolve-Path $stageRoot).Path.TrimEnd('\', '/')
$fs = [System.IO.File]::Open($zipPath, [System.IO.FileMode]::CreateNew)
try {
    $zip = New-Object System.IO.Compression.ZipArchive($fs, [System.IO.Compression.ZipArchiveMode]::Create, $false)
    try {
        $files = Get-ChildItem -Path $srcFull -Recurse -File
        foreach ($f in $files) {
            $rel = $f.FullName.Substring($srcFull.Length + 1).Replace('\', '/')
            [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
                $zip, $f.FullName, $rel, [System.IO.Compression.CompressionLevel]::Optimal
            ) | Out-Null
        }
    } finally {
        $zip.Dispose()
    }
} finally {
    $fs.Dispose()
}

Remove-Item -Recurse -Force $stageRoot

$zipKb = [math]::Round((Get-Item $zipPath).Length / 1KB, 1)
$sha   = (Get-FileHash -Path $zipPath -Algorithm SHA256).Hash.ToLowerInvariant()
Write-Host ("PACKAGE_OK: {0} ({1} KB, sha256={2})" -f $zipPath, $zipKb, $sha)
