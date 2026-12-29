$ErrorActionPreference = 'Stop'

# Load XEDK and VS100COMNTOOLS from Machine environment if not yet visible in this shell.
foreach ($var in @('XEDK', 'VS100COMNTOOLS')) {
    if (-not [Environment]::GetEnvironmentVariable($var, 'Process')) {
        $val = [Environment]::GetEnvironmentVariable($var, 'Machine')
        if (-not $val) { throw "$var environment variable is not set." }
        [Environment]::SetEnvironmentVariable($var, $val, 'Process')
    }
}

$msbuild = 'C:\Windows\Microsoft.NET\Framework\v4.0.30319\MSBuild.exe'
if (-not (Test-Path $msbuild)) { throw "MSBuild v4.0 not found at $msbuild" }

$proj = Join-Path $PSScriptRoot 'metro360-redux.vcxproj'
& $msbuild $proj /p:Configuration="Release Retail" /p:Platform="Xbox 360" /t:Rebuild /v:minimal
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$xex = Join-Path $PSScriptRoot 'Build\metro360-redux.xex'
if (-not (Test-Path $xex)) { throw "Expected output missing: $xex" }
$info = Get-Item $xex
Write-Output ("BUILD_OK: {0} ({1} bytes)" -f $info.FullName, $info.Length)
