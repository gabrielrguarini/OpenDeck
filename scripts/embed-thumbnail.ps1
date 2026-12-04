$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$images = @(Get-ChildItem -LiteralPath $projectRoot -File -Filter 'OpenDeck_*Palco Neon de*.png')
if ($images.Count -ne 1) { throw "Expected one OpenDeck Palco Neon PNG in $projectRoot" }
$imagePath = $images[0].FullName
$headerPath = Join-Path $projectRoot 'include/opendeck-idle-thumbnail.h'
if (!(Test-Path -LiteralPath $imagePath -PathType Leaf)) { throw "Missing thumbnail image: $imagePath" }

$width = 320
$height = 180
$source = [System.Drawing.Bitmap]::new($imagePath)
$bitmap = [System.Drawing.Bitmap]::new($width,$height,[System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$graphics = [System.Drawing.Graphics]::FromImage($bitmap)
try {
    $graphics.Clear([System.Drawing.Color]::FromArgb(255,8,17,32))
    $graphics.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $graphics.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $scale = [Math]::Max($width / [double]$source.Width,$height / [double]$source.Height)
    $scaledWidth = [int][Math]::Ceiling($source.Width * $scale)
    $scaledHeight = [int][Math]::Ceiling($source.Height * $scale)
    $left = [int][Math]::Floor(($width - $scaledWidth) / 2.0)
    $top = [int][Math]::Floor(($height - $scaledHeight) / 2.0)
    $graphics.DrawImage($source,$left,$top,$scaledWidth,$scaledHeight)
} finally {
    $graphics.Dispose()
    $source.Dispose()
}

$rectangle = [System.Drawing.Rectangle]::new(0,0,$width,$height)
$data = $bitmap.LockBits($rectangle,[System.Drawing.Imaging.ImageLockMode]::ReadOnly,[System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$writer = [IO.StreamWriter]::new($headerPath,$false,[Text.UTF8Encoding]::new($false))
try {
    $writer.WriteLine('#pragma once')
    $writer.WriteLine('#include <cstdint>')
    $writer.WriteLine('namespace opendeck::idle_thumbnail {')
    $writer.WriteLine("inline constexpr unsigned int width = $width;")
    $writer.WriteLine("inline constexpr unsigned int height = $height;")
    $writer.WriteLine('inline constexpr std::uint8_t rgba[] = {')
    $row = [byte[]]::new($width * 4)
    for ($y = 0; $y -lt $height; $y++) {
        $rowAddress = [IntPtr]::Add($data.Scan0,$y * $data.Stride)
        [Runtime.InteropServices.Marshal]::Copy($rowAddress,$row,0,$row.Length)
        for ($x = 0; $x -lt $width; $x++) {
            $offset = $x * 4
            $writer.Write(('0x{0:X2},0x{1:X2},0x{2:X2},0x{3:X2},' -f $row[$offset+2],$row[$offset+1],$row[$offset],$row[$offset+3]))
        }
        $writer.WriteLine()
    }
    $writer.WriteLine('};')
    $writer.WriteLine('}')
} finally {
    $writer.Dispose()
    $bitmap.UnlockBits($data)
    $bitmap.Dispose()
}
