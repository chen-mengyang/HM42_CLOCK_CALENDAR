. "$PSScriptRoot/../link.ps1"
$folder=$PSScriptRoot
$file="$folder/planes.bin".Replace('\','/')
$prev=''
for($i=0;$i -lt 30;$i++){
    try{
        $log=Invoke-Link @('mem32 0x07fc8000,0x10',"savebin $file, 0x07fc8400, 0x7530")
        if(!($log -match '^07FC8000 = 50524556') -or !($log -match 'into file\.\.\.O.K.')){continue}
        $hash=(Get-FileHash $file).Hash
        if($hash -eq $prev){break}
        $prev=$hash
    }catch{continue}
}
if($i -ge 30){throw 'No stable framebuffer'}
Add-Type -AssemblyName System.Drawing
$b=[IO.File]::ReadAllBytes($file)
if($b.Length -ne 30000){throw 'Bad size'}
$img=[Drawing.Bitmap]::new(400,300)
for($y=0;$y -lt 300;$y++){
    for($x=0;$x -lt 400;$x++){
        $n=50*$y+($x -shr 3)
        $mask=128 -shr ($x -band 7)
        $color=if($b[15000+$n] -band $mask){[Drawing.Color]::Firebrick}elseif($b[$n] -band $mask){[Drawing.Color]::White}else{[Drawing.Color]::Black}
        $img.SetPixel($x,$y,$color)
    }
}
$img.Save("$folder/preview.png",[Drawing.Imaging.ImageFormat]::Png)
$img.Dispose()
$hash | Set-Content "$folder/planes.sha256"
