$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$icons=New-Object 'System.Collections.Generic.List[byte[]]'
$sizes=16,24,32,48,64,96,128,256
foreach($size in $sizes){
    $bmp=[Drawing.Bitmap]::new($size,$size)
    $g=[Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode=[Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.ScaleTransform($size/128,$size/128)
    function Write-NexoFace([string]$color,[int[]]$coord){
        $brush=[Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml($color))
        $points=for($i=0;$i -lt $coord.Length;$i+=2){[Drawing.Point]::new($coord[$i],$coord[$i+1])}
        $g.FillPolygon($brush,[Drawing.Point[]]$points)
        $brush.Dispose()
    }
    Write-NexoFace '#151b23' (5,23,22,5,122,5,122,104,104,122,5,122)
    Write-NexoFace '#ffb039' (22,98,22,30,41,30,81,78,81,30,101,30,101,98,82,98,42,51,42,98)
    Write-NexoFace '#ffe1b2' (42,30,52,30,75,57,75,69)
    $m=[IO.MemoryStream]::new()
    $bmp.Save($m,[Drawing.Imaging.ImageFormat]::Png)
    $icons.Add($m.ToArray())
    $m.Dispose();$g.Dispose();$bmp.Dispose()
}
$w=[IO.BinaryWriter]::new([IO.File]::Create("$PSScriptRoot\Nexo.ico"))
$w.Write([uint16]0);$w.Write([uint16]1);$w.Write([uint16]$sizes.Length)
$ofs=6+16*$sizes.Length
for($i=0;$i -lt $sizes.Length;$i++){
    $x=[byte]($sizes[$i]%256);$w.Write($x);$w.Write($x);$w.Write([uint16]0);$w.Write([uint16]1);$w.Write([uint16]32)
    $w.Write([uint32]$icons[$i].Length);$w.Write([uint32]$ofs);$ofs+=$icons[$i].Length
}
foreach($icon in $icons){$w.Write($icon)}
$w.Close()
