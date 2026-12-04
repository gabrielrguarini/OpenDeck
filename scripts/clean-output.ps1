$ErrorActionPreference = 'Stop'
$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$outputRoot = [IO.Path]::GetFullPath((Join-Path $projectRoot 'out'))
if ([IO.Path]::GetDirectoryName($outputRoot) -ne $projectRoot -or [IO.Path]::GetFileName($outputRoot) -ne 'out') {
    throw "Unexpected build output path: $outputRoot"
}
if (!(Test-Path -LiteralPath $outputRoot -PathType Container)) { return }
if ((Get-Item -LiteralPath $outputRoot).Attributes -band [IO.FileAttributes]::ReparsePoint) {
    throw 'Refusing to clean a redirected output directory.'
}

$sourceRoot = Join-Path $outputRoot 'source'
$requiredFiles = @(
    'PresentationSource.dll',
    'spout-source-v3.exe',
    'probe-powerpoint.ps1',
    'README.txt',
    'LICENSE.txt',
    'FFGL-LICENSE.txt',
    'GLEW-LICENSE.txt',
    'Spout-LICENSE.txt'
)
if (Test-Path -LiteralPath $sourceRoot -PathType Container) {
    if ((Get-Item -LiteralPath $sourceRoot).Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw 'Refusing to clean a redirected source directory.'
    }
    foreach ($item in Get-ChildItem -LiteralPath $sourceRoot -Force) {
        if ($item.PSIsContainer -or $requiredFiles -notcontains $item.Name) {
            Remove-Item -LiteralPath $item.FullName -Recurse -Force
        }
    }
}
foreach ($item in Get-ChildItem -LiteralPath $outputRoot -Force) {
    if ($item.FullName -ne $sourceRoot) {
        Remove-Item -LiteralPath $item.FullName -Recurse -Force
    }
}
