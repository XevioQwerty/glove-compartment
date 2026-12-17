# Renders the Gloves row like Too Much Baggage renders Stash Bags (same size, typeface, ink and fade).
param([string]$Destination)
Add-Type -AssemblyName System.Drawing
$null = New-Item -ItemType Directory -Path $Destination -Force
$px = [Drawing.GraphicsUnit]::Pixel
$font = [Drawing.Font]::new('Segoe UI',54,[Drawing.FontStyle]::Regular,$px)
$small = [Drawing.Font]::new('Segoe UI',34,[Drawing.FontStyle]::Regular,$px)
$ink = [Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(37,37,51))
$soft = [Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(170,37,37,51))
$format = [Drawing.StringFormat]::GenericTypographic.Clone()
$format.LineAlignment = [Drawing.StringAlignment]::Center
$format.FormatFlags = $format.FormatFlags -bor [Drawing.StringFormatFlags]::NoWrap -bor [Drawing.StringFormatFlags]::MeasureTrailingSpaces
$format.Trimming = [Drawing.StringTrimming]::None
$script:tight = @()
function Save-Row([string]$name, [scriptblock]$paint) {
    $bmp = [Drawing.Bitmap]::new(976,128)
    $g = [Drawing.Graphics]::FromImage($bmp)
    $g.TextRenderingHint = [Drawing.Text.TextRenderingHint]::AntiAliasGridFit
    & $paint $g
    $bmp.Save((Join-Path $Destination "$name.png"),[Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose()
}
function Write-Text($g,[string]$text,$face,$brush,[float]$x,[float]$y=-2) { $g.DrawString($text,$face,$brush,[Drawing.RectangleF]::new($x,$y,1400,128),$format) }
function Measure-Text($g,[string]$text,$face) { $g.MeasureString($text,$face,[Drawing.PointF]::Empty,$format).Width }
# Label, small count and the value on the right. The value shrinks only if it would touch the label.
function Write-Choice($g,[string]$left,[string]$count,[string]$value) {
    Write-Text $g $left $font $ink 32
    $used = 32 + (Measure-Text $g $left $font)
    if ($count) { Write-Text $g $count $small $soft ($used+20) 6; $used += 20 + (Measure-Text $g $count $small) }
    $room = 944 - $used - 32
    $width = Measure-Text $g $value $font
    if ($width -le $room) { Write-Text $g $value $font $ink (944-$width); return }
    $size = [float][Math]::Floor(54*$room/$width)
    $fit = [Drawing.Font]::new('Segoe UI',$size,[Drawing.FontStyle]::Regular,$px)
    Write-Text $g $value $fit $ink (944-(Measure-Text $g $value $fit))
    $script:tight += "{0:00}px {1} | {2}" -f $size,$left,$value
    $fit.Dispose()
}
Save-Row 'row' { param($g) Write-Text $g 'Gloves' $font ([Drawing.Brushes]::White) 32 }
Save-Row 'focus' { param($g)
    $g.CompositingMode = [Drawing.Drawing2D.CompositingMode]::SourceCopy
    $g.Clear([Drawing.Color]::FromArgb(253,255,255,255))
    for ($x=776; $x -lt 976; $x++) {
        $pen = [Drawing.Pen]::new([Drawing.Color]::FromArgb([int](253-140*($x-776)/199),255,255,255))
        $g.DrawLine($pen,$x,0,$x,127); $pen.Dispose()
    }
}
foreach ($pair in @('Default','Default'),@('None','No gloves')) {
    Save-Row "s$($pair[0])" { param($g) Write-Choice $g 'Gloves' '' $pair[1] }
    Save-Row "e$($pair[0])" { param($g) Write-Choice $g 'Gloves' '' "<  $($pair[1])  >" }
}
$groups = 'Story','Sports','Casual','Work','Tactical','Disposable','Chemical','Novelty','Hand wraps','Heat-resistant'
$rows = @(
    [pscustomobject]@{item='D63D6549';female=$false;group=1;name='Mayhem Racing Gloves'}
    [pscustomobject]@{item='51A1206F';female=$true;group=1;name='Mayhem Racing Gloves'})
foreach ($m in [regex]::Matches([IO.File]::ReadAllText((Join-Path $PSScriptRoot 'src\Catalog.inc')),'\{0x(\w+)u, *(true|false) *, *(true|false) *, *(\d+), *"([^"]+)"')) {
    $group = if ($m.Groups[3].Value -eq 'true') { 0 } else { 1 + [int]$m.Groups[4].Value }
    $rows += [pscustomobject]@{item=$m.Groups[1].Value.ToUpper();female=$m.Groups[2].Value -eq 'true';group=$group;name=$m.Groups[5].Value}
}
foreach ($set in $rows | Group-Object female,group) {
    $i = 0
    foreach ($row in $set.Group) {
        $i++
        $style = $groups[$row.group]
        $plain = $row.name -replace ' Gloves',''
        # Under its own style heading the style's word is redundant.
        $short = $plain
        if ($row.group -gt 0) { $short = (($plain -replace [regex]::Escape($style),'') -replace '\s+',' ').Trim() }
        if ($short -match '^\d*$') { $short = "Style $short".Trim() }
        Save-Row "s$($row.item)" { param($g) Write-Choice $g 'Gloves' '' $plain }
        Save-Row "e$($row.item)" { param($g) Write-Choice $g $style "$i / $($set.Count)" "<  $short  >" }
    }
}
"$((Get-ChildItem $Destination -Filter *.png).Count) images for $($rows.Count) gloves, $($script:tight.Count) shrunk to fit"
$script:tight | Sort-Object | Select-Object -First 8
