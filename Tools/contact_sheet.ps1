# Lays studio pictures out as labelled contact sheets.
#   powershell -File Tools/contact_sheet.ps1 -List <file.sheets> -Shots <folder of pngs> -Out <folder> [-Cols 6] [-CellW 360] [-Keep 0.42]
# The list has one line per picture: sheet <tab> picture name <tab> label. Keep is how much of each picture's width
# is kept, from its middle (the studio's pictures are wide, the people in them are not).
param([string]$List, [string]$Shots, [string]$Out, [int]$Cols = 6, [int]$CellW = 360, [double]$Keep = 0.42, [string]$Only = '')
Add-Type -AssemblyName System.Drawing
New-Item -ItemType Directory -Force $Out | Out-Null
$sheets = [ordered]@{}
foreach ($line in Get-Content $List) {
    $c = $line -split "`t"
    if ($c.Count -lt 3) { continue }
    if ($Only -and $c[0] -notlike $Only) { continue }
    if (-not $sheets.Contains($c[0])) { $sheets[$c[0]] = New-Object System.Collections.ArrayList }
    [void]$sheets[$c[0]].Add(@($c[1], $c[2]))
}
$font = New-Object System.Drawing.Font('Segoe UI', 11)
$title = New-Object System.Drawing.Font('Segoe UI Semibold', 15)
foreach ($name in $sheets.Keys) {
    $items = $sheets[$name]
    $cols = [math]::Min($Cols, $items.Count)
    $rows = [math]::Ceiling($items.Count / $cols)
    $cellH = [int]($CellW * (9.0 / 16.0) / $Keep)
    $label = 26
    $bmp = New-Object System.Drawing.Bitmap(($CellW * $cols), (40 + ($cellH + $label) * $rows))
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.InterpolationMode = 'HighQualityBicubic'
    $g.Clear([System.Drawing.Color]::FromArgb(24, 24, 26))
    $g.DrawString($name, $title, [System.Drawing.Brushes]::White, 8, 6)
    $missing = 0
    for ($i = 0; $i -lt $items.Count; $i++) {
        $x = $CellW * ($i % $cols); $y = 40 + ($cellH + $label) * [math]::Floor($i / $cols)
        $file = Join-Path $Shots ($items[$i][0] + '.png')
        if (Test-Path $file) {
            $im = [System.Drawing.Image]::FromFile($file)
            $sw = [int]($im.Width * $Keep); $sx = [int](($im.Width - $sw) / 2)
            $g.DrawImage($im, (New-Object System.Drawing.Rectangle($x, $y, $CellW, $cellH)), (New-Object System.Drawing.Rectangle($sx, 0, $sw, $im.Height)), 'Pixel')
            $im.Dispose()
        } else { $missing++ }
        $g.DrawString($items[$i][1], $font, [System.Drawing.Brushes]::Gainsboro, ($x + 4), ($y + $cellH + 3))
    }
    $file = Join-Path $Out ($name + '.jpg')
    $codec = [System.Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object { $_.MimeType -eq 'image/jpeg' }
    $ep = New-Object System.Drawing.Imaging.EncoderParameters(1)
    $ep.Param[0] = New-Object System.Drawing.Imaging.EncoderParameter([System.Drawing.Imaging.Encoder]::Quality, [long]88)
    $bmp.Save($file, $codec, $ep)
    $g.Dispose(); $bmp.Dispose()
    "$name : $($items.Count) pictures, $missing missing -> $file"
}
