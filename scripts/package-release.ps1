param(
    [Parameter(Mandatory = $true)]
    [ValidatePattern('^[A-Za-z0-9][A-Za-z0-9._-]*$')]
    [string] $Version
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$source = Join-Path $root 'out/source'
$release = Join-Path $root 'out/release'
$zip = Join-Path $release "OpenDeck-$Version-win-x64.zip"
$required = @(
    'PresentationSource.dll',
    'spout-source-v3.exe',
    'probe-powerpoint.ps1',
    'README.txt',
    'LICENSE.txt',
    'FFGL-LICENSE.txt',
    'GLEW-LICENSE.txt',
    'Spout-LICENSE.txt'
)

foreach ($name in $required) {
    if (-not (Test-Path -LiteralPath (Join-Path $source $name) -PathType Leaf)) {
        throw "Release input is missing: $name. Run scripts/build-source.cmd first."
    }
}

& (Join-Path $PSScriptRoot 'clean-output.ps1')
New-Item -ItemType Directory -Path $release -Force | Out-Null
if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
$files = $required | ForEach-Object { Join-Path $source $_ }
Compress-Archive -Path $files -DestinationPath $zip -CompressionLevel Optimal
Write-Output "Created $zip"

& (Join-Path $PSScriptRoot 'build-installer.ps1') -Version $Version
