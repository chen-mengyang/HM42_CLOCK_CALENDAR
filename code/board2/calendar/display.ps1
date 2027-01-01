. "$PSScriptRoot/../link.ps1"
$folder=$PSScriptRoot
$stamp=((Get-Content "$folder/frame.log" -Last 1) -split '\s+')[2]
if($stamp -notmatch '^[0-9A-F]{8}$'){throw 'Invalid preview metadata'}
if((Get-FileHash "$folder/planes.bin").Hash -ne (Get-Content "$folder/planes.sha256")){throw 'Preview changed'}
for($i=0;$i -lt 10;$i++){
    try {$state=Invoke-Link @('mem32 0x07fc8000,0x10');break}catch{if($i -eq 9){throw}}
}
if(!($state -match '^07FC8000 = 50524556 00A14013 0000000A') -or !($state -match "^07FC8030 = $stamp ")){throw 'Expected preview not present'}
try{
    $out=Invoke-Link @('w4 0x07fc8020, 0x474f3432','sleep 2600','mem32 0x07fc8000,0x10')
    $out -match '^07FC80' | Tee-Object "$folder/refresh.log"
}catch{Write-Warning 'Check the result before another activation'}
for($i=0;$i -lt 20;$i++){
    if($i -eq 0){Start-Sleep -Seconds 38}else{Start-Sleep -Seconds 2}
    try{$out=Invoke-Link @('mem32 0x07fc8000,0x10')}catch{continue}
    $out -match '^07FC80' | Tee-Object "$folder/refresh.log" -Append
    if($out -match '^07FC8000 = 444F4E45'){return}
    if($out -match '^07FC8000 = (BAD0|5052|4944)'){throw 'Display did not complete'}
}
throw 'No confirmed refresh'
