$ErrorActionPreference = "Stop"

$msbuild = "C:\Windows\Microsoft.NET\Framework\v4.0.30319\MSBuild.exe"
$proj    = Join-Path $PSScriptRoot "MetroLayoutEditor.vcxproj"

if (-not (Test-Path $msbuild)) {
    throw "MSBuild v4.0 not found at $msbuild"
}

& $msbuild $proj /p:Configuration="Release Retail" /p:Platform="Xbox 360" /t:Build /v:minimal /nologo
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

$xex = Join-Path $PSScriptRoot "Build\MetroLayoutEditor.xex"
if (-not (Test-Path $xex)) {
    throw "Expected output missing: $xex"
}
$bytes = [System.IO.File]::ReadAllBytes($xex)
$magic = [System.Text.Encoding]::ASCII.GetString($bytes, 0, 4)
Write-Host ("BUILD_OK: " + $xex + " (" + $bytes.Length + " bytes, magic=" + $magic + ")")
