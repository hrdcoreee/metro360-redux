$ErrorActionPreference = "Stop"
$proj = Join-Path $PSScriptRoot "Metro360Studio.csproj"
$out  = Join-Path $PSScriptRoot "dist"

dotnet publish $proj -c Release -r win-x64 --self-contained true `
    -p:PublishSingleFile=true `
    -p:IncludeNativeLibrariesForSelfExtract=true `
    -p:EnableCompressionInSingleFile=true `
    -o $out

if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$exe = Join-Path $out "Metro360Studio.exe"
if (-not (Test-Path $exe)) { throw "Expected output missing: $exe" }
$sz = (Get-Item $exe).Length
Write-Host ("PUBLISH_OK: " + $exe + " (" + [math]::Round($sz / 1MB, 1) + " MB)")
