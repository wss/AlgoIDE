Add-Type -AssemblyName System.Drawing

function Save-Png {
    param(
        [string]$Path,
        [int]$Width,
        [int]$Height,
        [scriptblock]$Draw
    )
    $bmp = New-Object System.Drawing.Bitmap $Width, $Height
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::ClearTypeGridFit
    & $Draw $g $Width $Height
    $g.Dispose()
    $bmp.Save($Path, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
}

$dir = Split-Path -Parent $MyInvocation.MyCommand.Path
$bold = [System.Drawing.FontStyle]::Bold
$bg = [System.Drawing.Color]::FromArgb(255, 15, 20, 28)
$accent = [System.Drawing.Color]::FromArgb(255, 47, 111, 235)
$muted = [System.Drawing.Color]::FromArgb(255, 139, 152, 165)
$wizardW = 680
$bannerH = 50
$contentH = 470

Save-Png -Path (Join-Path $dir 'banner.png') -Width $wizardW -Height $bannerH -Draw {
    param($g, $w, $h)
    $g.Clear($bg)
    $line = New-Object System.Drawing.SolidBrush $accent
    $g.FillRectangle($line, 0, 0, $w, 3)
    $line.Dispose()
}

Save-Png -Path (Join-Path $dir 'logo.png') -Width 56 -Height 56 -Draw {
    param($g, $w, $h)
    $blue = New-Object System.Drawing.SolidBrush $accent
    $g.FillEllipse($blue, 3, 3, 50, 50)
    $blue.Dispose()
    $font = New-Object System.Drawing.Font('Segoe UI', 20, $bold)
    $sf = New-Object System.Drawing.StringFormat
    $sf.Alignment = [System.Drawing.StringAlignment]::Center
    $sf.LineAlignment = [System.Drawing.StringAlignment]::Center
    $g.DrawString('A', $font, [System.Drawing.Brushes]::White, `
        (New-Object System.Drawing.RectangleF 0, 0, $w, $h), $sf)
    $font.Dispose()
}

Save-Png -Path (Join-Path $dir 'window_icon.png') -Width 256 -Height 256 -Draw {
    param($g, $w, $h)
    $g.Clear($bg)
    $blue = New-Object System.Drawing.SolidBrush $accent
    $g.FillEllipse($blue, 28, 28, 200, 200)
    $blue.Dispose()
    $font = New-Object System.Drawing.Font('Segoe UI', 96, $bold)
    $sf = New-Object System.Drawing.StringFormat
    $sf.Alignment = [System.Drawing.StringAlignment]::Center
    $sf.LineAlignment = [System.Drawing.StringAlignment]::Center
    $g.DrawString('A', $font, [System.Drawing.Brushes]::White, `
        (New-Object System.Drawing.RectangleF 0, 0, $w, $h), $sf)
    $font.Dispose()
}

# Narrow watermark — IFW uses image width as left column width.
Save-Png -Path (Join-Path $dir 'watermark.png') -Width 118 -Height $contentH -Draw {
    param($g, $w, $h)
    $g.Clear($bg)
    $line = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 31, 41, 55))
    $g.FillRectangle($line, ($w - 1), 0, 1, $h)
    $line.Dispose()
    $font = New-Object System.Drawing.Font('Segoe UI', 14, $bold)
    $sf = New-Object System.Drawing.StringFormat
    $sf.Alignment = [System.Drawing.StringAlignment]::Center
    $g.DrawString('AlgoIDE', $font, (New-Object System.Drawing.SolidBrush $accent), `
        (New-Object System.Drawing.RectangleF 0, 46, $w, 28), $sf)
    $font.Dispose()
    $small = New-Object System.Drawing.Font('Segoe UI', 8)
    $lines = @(
        'C++17',
        'Run / Test',
        'GDB Debug',
        'LeetCode'
    )
    $y = 92
    foreach ($line in $lines) {
        $g.DrawString($line, $small, (New-Object System.Drawing.SolidBrush $muted), `
            (New-Object System.Drawing.RectangleF 4, $y, ($w - 8), 18), $sf)
        $y += 22
    }
    $small.Dispose()
}

Write-Host 'Generated banner.png, logo.png, window_icon.png, watermark.png'
