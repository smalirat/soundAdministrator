# Generates every .ico of the project from the Fluent UI System Icons SVGs in res\icons\fluent:
#   res\app.ico          program icon (white glyph on a blue rounded square)
#   res\tray_stereo.ico  tray, mode E (stereo protected)
#   res\tray_mic.ico     tray, mode M (headset microphone)
#   res\tray_none.ico    tray, no headset
#   res\logo.png         256 px logo for the README
#
# SVGs are drawn with WPF (built into Windows), so no extra tools are needed.
# Usage: powershell -ExecutionPolicy Bypass -File res\make_icons.ps1
Add-Type -AssemblyName PresentationCore, WindowsBase

$icons = Join-Path $PSScriptRoot 'icons\fluent'
$designSizes = 16, 20, 24, 32, 48     # sizes Fluent draws by hand

function Color($hex) { [System.Windows.Media.ColorConverter]::ConvertFromString($hex) }

# Fluent designs a glyph for each size; use the closest one at or above the target
# (or the biggest one), so small icons use the version drawn for small sizes.
function Get-GlyphFile($name, $style, $pixels) {
    $size = ($designSizes | Where-Object { $_ -ge $pixels } | Select-Object -First 1)
    if (-not $size) { $size = $designSizes[-1] }
    Join-Path $icons "ic_fluent_${name}_${size}_${style}.svg"
}

# Draws the paths of an SVG into a DrawingContext, scaled into the given square.
function Draw-Svg($dc, $file, $color, $x, $y, $size) {
    [xml]$svg = Get-Content $file -Raw
    $viewBox = ($svg.svg.viewBox -split ' ')[2] -as [double]
    $scale = $size / $viewBox
    $brush = New-Object System.Windows.Media.SolidColorBrush (Color $color)
    $dc.PushTransform((New-Object System.Windows.Media.TranslateTransform $x, $y))
    $dc.PushTransform((New-Object System.Windows.Media.ScaleTransform $scale, $scale))
    foreach ($p in $svg.svg.path) {
        $dc.DrawGeometry($brush, $null, [System.Windows.Media.Geometry]::Parse($p.d))
    }
    $dc.Pop(); $dc.Pop()
}

# Renders one square image with a drawing script block and returns it as PNG bytes.
function Render-Png($pixels, [scriptblock]$draw) {
    $visual = New-Object System.Windows.Media.DrawingVisual
    $dc = $visual.RenderOpen()
    & $draw $dc $pixels
    $dc.Close()
    $bmp = New-Object System.Windows.Media.Imaging.RenderTargetBitmap $pixels, $pixels, 96, 96, ([System.Windows.Media.PixelFormats]::Pbgra32)
    $bmp.Render($visual)
    $enc = New-Object System.Windows.Media.Imaging.PngBitmapEncoder
    $enc.Frames.Add([System.Windows.Media.Imaging.BitmapFrame]::Create($bmp))
    $ms = New-Object System.IO.MemoryStream
    $enc.Save($ms)
    ,$ms.ToArray()
}

# .ico file: header (6 bytes) + one 16-byte entry per image + the PNG data.
function Write-Ico($path, $sizes, [scriptblock]$draw) {
    $pngs = foreach ($s in $sizes) { ,(Render-Png $s $draw) }
    $out = New-Object System.IO.MemoryStream
    $w = New-Object System.IO.BinaryWriter $out
    $w.Write([UInt16]0); $w.Write([UInt16]1); $w.Write([UInt16]$sizes.Count)
    $offset = 6 + 16 * $sizes.Count
    for ($i = 0; $i -lt $sizes.Count; $i++) {
        $s = $sizes[$i]; $len = $pngs[$i].Length
        $w.Write([byte]($s % 256)); $w.Write([byte]($s % 256))   # 256 is written as 0
        $w.Write([byte]0); $w.Write([byte]0)                        # palette, reserved
        $w.Write([UInt16]1); $w.Write([UInt16]32)                   # planes, bits per pixel
        $w.Write([UInt32]$len); $w.Write([UInt32]$offset)
        $offset += $len
    }
    foreach ($p in $pngs) { $w.Write($p) }
    $w.Flush()
    [System.IO.File]::WriteAllBytes($path, $out.ToArray())
    Write-Host "Generated $path"
}

# --- Program logo: white headphones with sound wave on a Fluent-blue rounded square ---
$drawLogo = {
    param($dc, $px)
    $radius = $px * 0.22
    $bg = New-Object System.Windows.Media.SolidColorBrush (Color '#0F6CBD')
    $dc.DrawRoundedRectangle($bg, $null, (New-Object System.Windows.Rect 0, 0, $px, $px), $radius, $radius)
    $glyph = [math]::Round($px * 0.78)
    $offset = ($px - $glyph) / 2
    Draw-Svg $dc (Get-GlyphFile 'headphones_sound_wave' 'filled' $glyph) '#FFFFFF' $offset $offset $glyph
}
Write-Ico (Join-Path $PSScriptRoot 'app.ico') @(16, 20, 24, 32, 40, 48, 64, 256) $drawLogo
[System.IO.File]::WriteAllBytes((Join-Path $PSScriptRoot 'logo.png'), (Render-Png 256 $drawLogo))
Write-Host "Generated $(Join-Path $PSScriptRoot 'logo.png')"

# --- Tray icons: a colored glyph filling the icon (Fluent glyphs include their own padding) ---
$traySizes = @(16, 20, 24, 32, 40, 48)   # small-icon size at 100%..300% scaling
function Tray-Drawer($name, $style, $color) {
    { param($dc, $px) Draw-Svg $dc (Get-GlyphFile $name $style $px) $color 0 0 $px }.GetNewClosure()
}
Write-Ico (Join-Path $PSScriptRoot 'tray_stereo.ico') $traySizes (Tray-Drawer 'headphones_sound_wave' 'filled' '#16C60C')
Write-Ico (Join-Path $PSScriptRoot 'tray_mic.ico')    $traySizes (Tray-Drawer 'mic' 'filled' '#F7630C')
Write-Ico (Join-Path $PSScriptRoot 'tray_none.ico')   $traySizes (Tray-Drawer 'headphones' 'regular' '#8A8A8A')
