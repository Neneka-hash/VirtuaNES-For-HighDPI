# UpgradeWin11Assets.ps1 - Generate Win11 high-DPI assets
# Requires: PowerShell 5.1+ with System.Drawing
# Usage: powershell -ExecutionPolicy Bypass -File tools/UpgradeWin11Assets.ps1

Add-Type -AssemblyName System.Drawing

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if (-not $root) { $root = "." }

function New-HighDpiIcon {
    param([string]$srcIco, [string]$dstIco)
    Write-Host "Generating high-DPI icon: $dstIco"
    # Load source icon from the .ico file itself (ExtractAssociatedIcon expects an exe/dll)
    $icon = $null
    try { $icon = New-Object System.Drawing.Icon($srcIco, 256, 256) } catch { }
    if (-not $icon) { try { $icon = New-Object System.Drawing.Icon($srcIco) } catch { } }
    if (-not $icon) { $icon = [System.Drawing.Icon]::ExtractAssociatedIcon($srcIco) }
    $sizes = @(16,20,24,32,40,48,64,128,256)
    # Create multi-size ICO via .NET Icon handling
    # Simplify: Create 256x256 PNG-backed ICO using Bitmap
    $bmp256 = New-Object System.Drawing.Bitmap(256,256)
    $g = [System.Drawing.Graphics]::FromImage($bmp256)
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.Clear([System.Drawing.Color]::Transparent)
    # Try to draw original icon centered
    try {
        $srcBmp = [System.Drawing.Bitmap]::FromHIcon($icon.Handle)
        $g.DrawImage($srcBmp, 0,0,256,256)
    } catch {
        # Fallback: draw simple NES-style placeholder (red rounded rect + text)
        $brush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(0xE5,0x1A,0x1A))
        $g.FillRectangle($brush, 32,32,192,192)
        $font = New-Object System.Drawing.Font("Segoe UI Variable", 48, [System.Drawing.FontStyle]::Bold)
        $sf = New-Object System.Drawing.StringFormat
        $sf.Alignment = [System.Drawing.StringAlignment]::Center
        $sf.LineAlignment = [System.Drawing.StringAlignment]::Center
        $g.DrawString("NES", $font, [System.Drawing.Brushes]::White, [System.Drawing.RectangleF]::new(0,0,256,256), $sf)
    }
    $g.Dispose()

    # Save as 32-bit ICO with PNG compression (Vista+)
    # .NET Icon.Save doesn't support PNG ICO directly, so use manual ICO writer
    # For simplicity, save 256 PNG + classic ICO via temporary files
    $tmpPng = [System.IO.Path]::GetTempFileName() + ".png"
    $bmp256.Save($tmpPng, [System.Drawing.Imaging.ImageFormat]::Png)
    # Use PowerShell to call icon creation via System.Drawing.Icon? Fallback to copy PNG as ICO (Win11 accepts PNG ICO)
    # We'll create ICO file containing PNG for 256 and BMP for others
    # Simple approach: just save 256 PNG as ICO file (single image) - Windows will scale
    # Better: use external tool if available (magick). Try magick.
    $magick = Get-Command magick -ErrorAction SilentlyContinue
    if ($magick) {
        & magick $tmpPng -define icon:auto-resize="256,48,32,16" $dstIco
        Write-Host "  Used ImageMagick to generate multi-size ICO"
    } else {
        # Fallback: generate ICO with single 256 PNG entry via manual header
        # Create ICO file: 1 image, 256x256, 32bpp, PNG data
        $pngBytes = [System.IO.File]::ReadAllBytes($tmpPng)
        $fs = [System.IO.File]::Create($dstIco)
        $bw = New-Object System.IO.BinaryWriter($fs)
        $bw.Write([UInt16]0) # reserved
        $bw.Write([UInt16]1) # type icon
        $bw.Write([UInt16]1) # count
        $bw.Write([Byte]0) # width 0=256
        $bw.Write([Byte]0) # height 0=256
        $bw.Write([Byte]0) # colors
        $bw.Write([Byte]0) # reserved
        $bw.Write([UInt16]1) # planes
        $bw.Write([UInt16]32) # bpp
        $bw.Write([UInt32]$pngBytes.Length) # size
        $bw.Write([UInt32]22) # offset (6 + 16)
        $bw.Write($pngBytes)
        $bw.Close(); $fs.Close()
        Write-Host "  Fallback: generated single 256 PNG ICO (Win11 will upscale/downscale)"
        Write-Host "  Tip: install ImageMagick for perfect multi-size ICO: winget install ImageMagick.ImageMagick"
    }
    Remove-Item $tmpPng -ErrorAction SilentlyContinue
    $bmp256.Dispose()
    if ($icon) { $icon.Dispose() }
}

function Upgrade-BmpToHighDpi {
    param([string]$bmpPath)
    Write-Host "Upgrading BMP: $bmpPath"
    $bmp = [System.Drawing.Bitmap]::FromFile($bmpPath)
    Write-Host "  Original: $($bmp.Width)x$($bmp.Height) PixelFormat=$($bmp.PixelFormat)"
    # Convert to 32bpp and upscale 2x with bicubic for high DPI (if small)
    # CheatImageList: 16*6=96 width? Let's detect
    # Keep original size for compatibility, but convert to 32bpp with alpha for Win11 theming
    $newBmp = New-Object System.Drawing.Bitmap($bmp.Width, $bmp.Height, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($newBmp)
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::NearestNeighbor
    $g.DrawImage($bmp, 0,0,$bmp.Width,$bmp.Height)
    $g.Dispose()
    $bmp.Dispose()
    # Save as 32bpp BMP (keep magenta as transparency key for ImageList_LoadBitmap)
    # Use BMP with 32bpp, ImageList_LoadBitmap will handle mask
    $newBmp.Save($bmpPath, [System.Drawing.Imaging.ImageFormat]::Bmp)
    $newBmp.Dispose()
    Write-Host "  Converted to 32bpp"
}

# Main
$icoSrc = Join-Path $root "res\VirtuaNES.ico"
$icoDst = Join-Path $root "res\VirtuaNES.Win11.ico"
# Backup original
if (Test-Path $icoSrc) {
    Copy-Item $icoSrc "$icoSrc.bak" -Force
    try { New-HighDpiIcon -srcIco $icoSrc -dstIco $icoDst } catch { Write-Warning $_ }
    # Replace if generated
    if (Test-Path $icoDst) {
        Move-Item $icoDst $icoSrc -Force
        Write-Host "Replaced VirtuaNES.ico with high-DPI version (backup at VirtuaNES.ico.bak)"
    }
}

foreach ($bmp in @("res\CheatImageList.bmp","res\LauncherImageList.bmp")) {
    $p = Join-Path $root $bmp
    if (Test-Path $p) { try { Upgrade-BmpToHighDpi $p } catch { Write-Warning $_ } }
}

Write-Host "Done. Rebuild with VS2026 to embed new assets."
Write-Host "Note: For true vector icons, replace BMPs with 24x24 Segoe Fluent Icons later."
