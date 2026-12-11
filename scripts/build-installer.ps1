param(
    [ValidatePattern('^[A-Za-z0-9][A-Za-z0-9._-]*$')]
    [string] $Version = 'dev'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$source = Join-Path $root 'out/source'
$release = Join-Path $root 'out/release'
$installerSource = Join-Path $PSScriptRoot 'installer.cs'
$installer = Join-Path $release "OpenDeck-$Version-Setup.exe"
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

if (!(Test-Path -LiteralPath $installerSource -PathType Leaf)) {
    throw 'Installer source is missing: scripts/installer.cs'
}
foreach ($name in $required) {
    if (!(Test-Path -LiteralPath (Join-Path $source $name) -PathType Leaf)) {
        throw "Release input is missing: $name. Run scripts/build-source.cmd first."
    }
}

$compiler = Join-Path $env:WINDIR 'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
if (!(Test-Path -LiteralPath $compiler -PathType Leaf)) {
    throw 'The .NET Framework 4.x compiler (csc.exe) is required to build the installer.'
}

New-Item -ItemType Directory -Path $release -Force | Out-Null
$stage = Join-Path ([IO.Path]::GetTempPath()) ('OpenDeckInstaller-' + [guid]::NewGuid().ToString('N'))
$payload = Join-Path $stage 'payload'
$archive = Join-Path $stage 'OpenDeckPayload.zip'
New-Item -ItemType Directory -Path $payload -Force | Out-Null

try {
    foreach ($name in $required) {
        Copy-Item -LiteralPath (Join-Path $source $name) -Destination $payload
    }

    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::CreateFromDirectory(
        $payload,
        $archive,
        [IO.Compression.CompressionLevel]::Optimal,
        $false
    )

    $arguments = @(
        '/nologo',
        '/target:winexe',
        '/platform:x64',
        '/optimize+',
        '/reference:System.Windows.Forms.dll',
        '/reference:System.Drawing.dll',
        '/reference:System.IO.Compression.dll',
        '/reference:System.IO.Compression.FileSystem.dll',
        "/resource:$archive,OpenDeckPayload.zip",
        "/out:$installer",
        $installerSource
    )
    & $compiler @arguments
    if ($LASTEXITCODE -ne 0) { throw "Installer compilation failed with exit code $LASTEXITCODE." }

    Write-Output "Created $installer"
}
finally {
    $tempRoot = [IO.Path]::GetFullPath([IO.Path]::GetTempPath()).TrimEnd('\') + '\'
    $stageFullPath = [IO.Path]::GetFullPath($stage)
    if ($stageFullPath.StartsWith($tempRoot, [StringComparison]::OrdinalIgnoreCase) -and (Test-Path -LiteralPath $stageFullPath)) {
        Remove-Item -LiteralPath $stageFullPath -Recurse -Force
    }
}
