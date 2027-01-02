# make-sonar-ico.ps1 — generates assets\icons\sonar.ico (multi-size) from the
# unified brand PNG used across the product. Entries are written as 32-bit DIB
# (BITMAPINFOHEADER + bottom-up BGRA + zeroed AND mask) because rc.exe rejects
# PNG-compressed ICO entries ("old DIB ... pass it through SDKPAINT", RC2176).
# One-shot asset generator; rerun only when the brand artwork changes.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$proj = Split-Path $PSScriptRoot -Parent
$src  = Join-Path $proj 'references\icons-modes\sonar-brand-unified.png'
$dst  = Join-Path $proj 'assets\icons\sonar.ico'
$sizes = @(256,128,64,48,32,24,16)

$image = [System.Drawing.Image]::FromFile($src)
$entries = @()
foreach ($s in $sizes) {
    $bmp = New-Object System.Drawing.Bitmap($s,$s,[System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::HighQuality
    $g.DrawImage($image, 0, 0, $s, $s)
    $g.Dispose()

    $rect = New-Object System.Drawing.Rectangle(0,0,$s,$s)
    $data = $bmp.LockBits($rect,[System.Drawing.Imaging.ImageLockMode]::ReadOnly,[System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $stride = $data.Stride
    $pixels = New-Object byte[] ($stride * $s)
    [System.Runtime.InteropServices.Marshal]::Copy($data.Scan0, $pixels, 0, $pixels.Length)
    $bmp.UnlockBits($data)
    $bmp.Dispose()

    # BITMAPINFOHEADER (40 bytes): height doubled (XOR image + AND mask).
    $dib = New-Object System.IO.MemoryStream
    $dw = New-Object System.IO.BinaryWriter($dib)
    $dw.Write([uint32]40)          # biSize
    $dw.Write([int]$s)             # biWidth
    $dw.Write([int]($s * 2))       # biHeight (XOR + AND)
    $dw.Write([uint16]1)           # biPlanes
    $dw.Write([uint16]32)          # biBitCount
    $dw.Write([uint32]0)           # biCompression = BI_RGB
    $dw.Write([uint32]($s*$s*4))   # biSizeImage (XOR data; AND mask adds s/8 rows)
    $dw.Write([int]0); $dw.Write([int]0); $dw.Write([uint32]0); $dw.Write([uint32]0)
    # Bottom-up BGRA rows (GDI stores rows bottom-to-top).
    for ($y = $s - 1; $y -ge 0; $y--) {
        $rowStart = $y * $stride
        # Bitmap rows are BGRA in memory on x86/x64 little-endian already.
        $dw.Write($pixels, $rowStart, $s * 4)
    }
    # AND mask: 1 bit per pixel, rows padded to 32 bits, all zero (alpha used).
    $maskRow = [int][Math]::Ceiling($s / 32.0) * 4
    $mask = New-Object byte[] ($maskRow * $s)
    $dw.Write($mask, 0, $mask.Length)
    $dw.Flush()
    $entries += ,($dib.ToArray())
    $dib.Dispose()
}
$image.Dispose()

$out = New-Object System.IO.MemoryStream
$w = New-Object System.IO.BinaryWriter($out)
$w.Write([uint16]0)           # reserved
$w.Write([uint16]1)           # type: icon
$w.Write([uint16]$sizes.Count)
# ICONDIRENTRY is 16 bytes: w,h,palette,reserved (1 each) + planes (2) +
# bitCount (2) + size (4) + offset (4). Header 6 + 16*n, then image blobs.
$offset = 6 + 16*$sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $e = $entries[$i]
    $s = $sizes[$i]
    $w.Write([byte]$(if ($s -ge 256) { 0 } else { $s }))   # width (0 = 256)
    $w.Write([byte]$(if ($s -ge 256) { 0 } else { $s }))   # height (0 = 256)
    $w.Write([byte]0)          # color palette
    $w.Write([byte]0)          # reserved
    $w.Write([uint16]1)        # planes
    $w.Write([uint16]32)       # bit count
    $w.Write([uint32]$e.Length)
    $w.Write([uint32]$offset)
    $offset += $e.Length
}
foreach ($e in $entries) { $w.Write($e) }
$w.Flush()
[System.IO.File]::WriteAllBytes($dst, $out.ToArray())
$w.Dispose(); $out.Dispose()
Write-Output "ICO written: $dst ($((Get-Item $dst).Length) bytes, sizes: $($sizes -join ','))"