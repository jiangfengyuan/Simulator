param([Parameter(Mandatory=$true)][string]$OutputPath)
# Build the app resource from the same small set of vector primitives used by AppKit.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
[xml]$art = Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot '..\macos\Simulator.svg')
$parts = @()
foreach ($pixels in @(16,24,32,48,64,128,256)) {
    $bitmap = [Drawing.Bitmap]::new($pixels,$pixels)
    $g = [Drawing.Graphics]::FromImage($bitmap)
    $g.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.ScaleTransform($pixels/1024.0,$pixels/1024.0)
    foreach ($item in $art.svg.ChildNodes) {
        if ($item.LocalName -eq 'title') { continue }
        $brush = [Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml($item.fill))
        if ($item.LocalName -eq 'rect') {
            $path = [Drawing.Drawing2D.GraphicsPath]::new()
            $x = [int]$item.x
            $y = [int]$item.y
            $d = [int]$item.rx * 2
            $x2 = $x + [int]$item.width - $d
            $y2 = $y + [int]$item.height - $d
            $path.AddArc($x,$y,$d,$d,180,90)
            $path.AddArc($x2,$y,$d,$d,270,90)
            $path.AddArc($x2,$y2,$d,$d,0,90)
            $path.AddArc($x,$y2,$d,$d,90,90)
            $path.CloseFigure()
            $g.FillPath($brush,$path)
            $path.Dispose()
        } elseif ($item.LocalName -eq 'polygon') {
            $points = foreach ($pair in $item.points.Split(' ')) {
                $a,$b = $pair.Split(',')
                [Drawing.Point]::new([int]$a,[int]$b)
            }
            $g.FillPolygon($brush,[Drawing.Point[]]$points)
        } else { throw 'Unsupported vector element' }
        $brush.Dispose()
    }
    $stream = [IO.MemoryStream]::new()
    $bitmap.Save($stream,[Drawing.Imaging.ImageFormat]::Png)
    $parts += @{side=$pixels%256; data=$stream.ToArray()}
    $g.Dispose()
    $bitmap.Dispose()
    $stream.Dispose()
}
$writer = [IO.BinaryWriter]::new([IO.File]::Create($OutputPath))
try {
    $writer.Write([uint16]0)
    $writer.Write([uint16]1)
    $writer.Write([uint16]$parts.Count)
    $pos = 6 + 16*$parts.Count
    foreach ($p in $parts) {
        $writer.Write([byte]$p.side)
        $writer.Write([byte]$p.side)
        $writer.Write([uint16]0)
        $writer.Write([uint16]1)
        $writer.Write([uint16]32)
        $writer.Write([uint32]$p.data.Length)
        $writer.Write([uint32]$pos)
        $pos += $p.data.Length
    }
    foreach ($p in $parts) { $writer.Write([byte[]]$p.data) }
} finally { $writer.Dispose() }
