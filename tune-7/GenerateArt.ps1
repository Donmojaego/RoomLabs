param([ValidateRange(128,6000)][int]$Size=1024,[string]$Destination="$PSScriptRoot/art")
Add-Type -AssemblyName System.Drawing
New-Item -ItemType Directory -Force $Destination | Out-Null
$inks=@('#68CFBD','#F5AB69','#AF9BFF')
$bases=@('#718588','#48474D','#525776')
function Fill-Metal($g,$r,[string]$from,[string]$to,[float]$angle){
    $brush=[Drawing.Drawing2D.LinearGradientBrush]::new($r,[Drawing.ColorTranslator]::FromHtml($from),[Drawing.ColorTranslator]::FromHtml($to),$angle)
    try{$g.FillEllipse($brush,$r)}finally{$brush.Dispose()}
}
for($i=0;$i -lt 3;$i++){
    foreach($part in 'cap','bezel'){
        $bitmap=[Drawing.Bitmap]::new($Size,$Size,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
        $g=[Drawing.Graphics]::FromImage($bitmap)
        $g.SmoothingMode=[Drawing.Drawing2D.SmoothingMode]::AntiAlias
        $g.ScaleTransform($Size/1000.0,$Size/1000.0)
        Fill-Metal $g ([Drawing.RectangleF]::new(8,8,984,984)) '#68737D' '#090B10' 81
        Fill-Metal $g ([Drawing.RectangleF]::new(29,29,942,942)) '#181E26' $inks[$i] 231
        Fill-Metal $g ([Drawing.RectangleF]::new(44,44,912,912)) '#141922' '#05080C' 81
        if($part -eq 'cap'){
            Fill-Metal $g ([Drawing.RectangleF]::new(97,97,806,806)) '#A6ADA8' $bases[$i] 54
            Fill-Metal $g ([Drawing.RectangleF]::new(116,116,768,768)) $bases[$i] '#161A21' 130
            for($r=380;$r -gt 75;$r-=4){
                $alpha=if($r%8 -eq 0){55}else{23}
                $pen=[Drawing.Pen]::new([Drawing.Color]::FromArgb($alpha,222,230,229),0.9)
                $g.DrawEllipse($pen,500-$r,500-$r,2*$r,2*$r)
                $pen.Dispose()
            }
        }else{
            Fill-Metal $g ([Drawing.RectangleF]::new(70,70,860,860)) $bases[$i] '#060A10' 65
            Fill-Metal $g ([Drawing.RectangleF]::new(90,90,820,820)) '#111C26' '#070C14' 62
        }
        $g.Dispose()
        $bitmap.Save((Join-Path $Destination "$part$i.png"),[Drawing.Imaging.ImageFormat]::Png)
        $bitmap.Dispose()
    }
}
