# make_ico.ps1 <image.png> <icon.ico>: writes an icon with the usual sizes. Each one is a PNG inside the file.
param([string]$Source, [string]$Target)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$image = [System.Drawing.Image]::FromFile($Source)
$sizes = 16, 20, 24, 32, 40, 48, 64, 256
$parts = foreach ($size in $sizes) {
    $bitmap = New-Object System.Drawing.Bitmap $size, $size
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    $graphics.InterpolationMode = 'HighQualityBicubic'
    $graphics.PixelOffsetMode = 'HighQuality'
    $graphics.DrawImage($image, 0, 0, $size, $size)
    $stream = New-Object System.IO.MemoryStream
    $bitmap.Save($stream, [System.Drawing.Imaging.ImageFormat]::Png)
    , $stream.ToArray()
}
$file = New-Object System.IO.BinaryWriter ([System.IO.File]::Create($Target))
$file.Write([uint16]0)
$file.Write([uint16]1) # an icon
$file.Write([uint16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $side = [byte]($sizes[$i] % 256) # 0 is 256
    $file.Write($side)
    $file.Write($side)
    $file.Write([uint16]0)
    $file.Write([uint16]1)
    $file.Write([uint16]32)
    $file.Write([uint32]$parts[$i].Length)
    $file.Write([uint32]$offset)
    $offset += $parts[$i].Length
}
foreach ($part in $parts) {
    $file.Write([byte[]]$part)
}
$file.Close()
