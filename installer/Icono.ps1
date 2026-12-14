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
    # Keep the original silhouette and monogram, including all tiny sizes.
    if($size -ge 48){
        $g.ResetTransform()
        $font=[Drawing.FontFamily]::new("Arial")
        $ink=[Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#ffe1b2'))
        $accent=[Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#ffb039'))
        $letters="BLACKOPS1"
        $row=[Drawing.Drawing2D.GraphicsPath]::new()
        $cursor=0.0
        for($i=0;$i -lt $letters.Length;$i++){
            $letter=[Drawing.Drawing2D.GraphicsPath]::new()
            $letter.AddString([string]$letters[$i],$font,[int][Drawing.FontStyle]::Bold,96,[Drawing.PointF]::Empty,[Drawing.StringFormat]::GenericTypographic)
            $bounds=$letter.GetBounds()
            if($i -eq 5 -or $i -eq 8){$cursor+=27}
            $t=[Drawing.Drawing2D.Matrix]::new()
            $t.Translate(($cursor-$bounds.X),0)
            $letter.Transform($t)
            if($i -ne 8){$row.AddPath($letter,$false)}
            $cursor+=($bounds.Width+11)
            $t.Dispose()
            if($i -ne 8){$letter.Dispose()}
        }
        $ratio=$size/128.0
        $top=[Math]::Round(104*$ratio)
        $height=[Math]::Round(116*$ratio)-$top
        $scaleX=79*$ratio/($cursor-11)
        $scaleY=$height/$row.GetBounds().Height
        $tr=[Drawing.Drawing2D.Matrix]::new([single]$scaleX,0,0,[single]$scaleY,[single](22*$ratio),[single]($top-$row.GetBounds().Y*$scaleY))
        $row.Transform($tr);$letter.Transform($tr)
        $g.FillPath($ink,$row);$g.FillPath($accent,$letter)
        $tr.Dispose();$letter.Dispose();$row.Dispose();$ink.Dispose();$accent.Dispose();$font.Dispose()
    }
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
