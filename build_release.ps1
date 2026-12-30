param(
    [switch]$SkipXboxBuild,
    [string[]]$StudioRuntimes = @('win-x64', 'linux-x64')
)

$ErrorActionPreference = 'Stop'

$repoRoot = $PSScriptRoot
$distDir  = Join-Path $repoRoot 'dist'
New-Item -ItemType Directory -Force -Path $distDir | Out-Null

Write-Host '======================================================'
Write-Host '  metro360-redux — Full Release Build'
Write-Host '======================================================'

# 1. Metro360 Studio (Windows + Linux)
& (Join-Path $repoRoot 'studio\build_release.ps1') -Runtimes $StudioRuntimes -ZipOutDir $distDir
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# 2. Xbox 360 package (plugin + on-console editor + clean runtime assets)
if ($SkipXboxBuild) {
    & (Join-Path $repoRoot 'build_xbox_package.ps1') -SkipBuild -OutDir $distDir
} else {
    & (Join-Path $repoRoot 'build_xbox_package.ps1') -OutDir $distDir
}
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host ''
Write-Host '======================================================'
Write-Host '  Release Artifacts Ready'
Write-Host '======================================================'
$expected = @(
    'Metro360Studio-win-x64.zip',
    'Metro360Studio-linux-x64.zip',
    'metro360-redux-xbox360.zip'
)
foreach ($name in $expected) {
    $p = Join-Path $distDir $name
    if (Test-Path $p) {
        $sz  = (Get-Item $p).Length
        $mb  = [math]::Round($sz / 1MB, 2)
        $sha = (Get-FileHash -Path $p -Algorithm SHA256).Hash.ToLowerInvariant()
        Write-Host ("  {0,-32} {1,7} MB  sha256={2}" -f $name, $mb, $sha)
    } else {
        Write-Host ("  {0,-32} [MISSING]" -f $name)
    }
}
