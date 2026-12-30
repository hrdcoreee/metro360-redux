param(
    [string[]]$Runtimes = @('win-x64', 'linux-x64'),
    [string]$ZipOutDir  = ''
)

$ErrorActionPreference = 'Stop'

$proj     = Join-Path $PSScriptRoot 'Metro360Studio.csproj'
$distRoot = Join-Path $PSScriptRoot 'dist'
if (-not $ZipOutDir) {
    $ZipOutDir = Join-Path (Split-Path $PSScriptRoot -Parent) 'dist'
}

New-Item -ItemType Directory -Force -Path $distRoot | Out-Null
New-Item -ItemType Directory -Force -Path $ZipOutDir | Out-Null

Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem

function New-CleanZipFromDir([string]$SourceDir, [string]$ZipPath) {
    if (Test-Path $ZipPath) { Remove-Item -Force $ZipPath }
    $srcFull = (Resolve-Path $SourceDir).Path.TrimEnd('\', '/')
    $fs = [System.IO.File]::Open($ZipPath, [System.IO.FileMode]::CreateNew)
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
}

foreach ($rid in $Runtimes) {
    Write-Host ("=== Publishing Metro360Studio for {0} ===" -f $rid)
    $out = Join-Path $distRoot $rid
    if (Test-Path $out) { Remove-Item -Recurse -Force $out }
    New-Item -ItemType Directory -Force -Path $out | Out-Null

    & dotnet publish $proj -c Release -r $rid --self-contained true `
        -p:PublishSingleFile=true `
        -p:IncludeNativeLibrariesForSelfExtract=true `
        -p:EnableCompressionInSingleFile=true `
        -o $out

    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    $binName = if ($rid.StartsWith('win-')) { 'Metro360Studio.exe' } else { 'Metro360Studio' }
    $binPath = Join-Path $out $binName
    if (-not (Test-Path $binPath)) {
        throw "Expected output missing: $binPath"
    }

    $zipPath = Join-Path $ZipOutDir ("Metro360Studio-{0}.zip" -f $rid)
    New-CleanZipFromDir -SourceDir $out -ZipPath $zipPath

    $binMb = [math]::Round((Get-Item $binPath).Length / 1MB, 1)
    $zipMb = [math]::Round((Get-Item $zipPath).Length / 1MB, 1)
    $sha   = (Get-FileHash -Path $zipPath -Algorithm SHA256).Hash.ToLowerInvariant()
    Write-Host ("PUBLISH_OK [{0}]: {1} ({2} MB) -> {3} ({4} MB, sha256={5})" -f $rid, $binPath, $binMb, $zipPath, $zipMb, $sha)
}
