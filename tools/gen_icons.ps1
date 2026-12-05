# ---------------------------------------------------------------------
# Vygeneruje ikony aplikace (PWA) do firmware/web/: icon-192.png a
# icon-512.png. Tmave pozadi, modry kruh, bile letadlo. Motiv je uprostred
# (v "bezpecne zone" 80 %), takze ikona funguje i jako maskable (Android
# si ji orizne do kruhu/ctverce).
# Spousti se rucne jen pri zmene vzhledu ikony (PNG jsou v repozitari):
#   powershell -ExecutionPolicy Bypass -File .\tools\gen_icons.ps1
# ---------------------------------------------------------------------
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
$root = Split-Path -Parent $PSScriptRoot
$webDir = Join-Path $root "firmware\web"

function New-Icon([int]$size, [string]$path) {
    $bmp = New-Object System.Drawing.Bitmap $size, $size
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.Clear([System.Drawing.Color]::FromArgb(255, 18, 22, 28))       # #12161c

    $s = $size / 100.0
    $blue = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 61, 139, 253)) # #3d8bfd
    $g.FillEllipse($blue, [float](14 * $s), [float](14 * $s), [float](72 * $s), [float](72 * $s))

    # letadlo shora (nos nahoru) v souradnicich 0-100
    $pts = @(
        @(50, 22), @(54, 30), @(54, 44), @(76, 54), @(76, 59), @(54, 54),
        @(53, 68), @(61, 74), @(61, 78), @(50, 75), @(39, 78), @(39, 74),
        @(47, 68), @(46, 54), @(24, 59), @(24, 54), @(46, 44), @(46, 30)
    )
    $pf = New-Object 'System.Drawing.PointF[]' $pts.Count
    for ($i = 0; $i -lt $pts.Count; $i++) {
        $pf[$i] = New-Object System.Drawing.PointF ([float]($pts[$i][0] * $s)), ([float]($pts[$i][1] * $s))
    }
    $white = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::White)
    $g.FillPolygon($white, $pf)

    $g.Dispose()
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    Write-Host ("  {0} ({1} B)" -f $path, (Get-Item $path).Length)
}

New-Icon 192 (Join-Path $webDir "icon-192.png")
New-Icon 512 (Join-Path $webDir "icon-512.png")
