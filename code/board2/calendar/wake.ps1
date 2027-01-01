# Catch this board's stock firmware on power-up, then start the live calendar.
# Only the small code/board2/read.bin SRAM probe runs before the normal loader.
param([int]$WaitSeconds=300, [switch]$KeepCalendar)
. "$PSScriptRoot/../link.ps1"
$ErrorActionPreference='Stop'
$until=[datetime]::UtcNow.AddSeconds($WaitSeconds)
$attempt=0
$ok=$false
$probe="$dir/read.bin".Replace('\','/')
$image=[IO.File]::ReadAllBytes($probe)
$pc=[BitConverter]::ToUInt32($image,4)
if([BitConverter]::ToUInt32($image,0) -ne 0x07fc3ff0 -or $image.Length -gt 0x3800 -or $pc -lt 0x07fc0001 -or $pc -ge 0x07fc0000+$image.Length){throw 'Invalid read probe vectors'}
$commands=@('h',"loadbin $probe, 0x07fc0000","verifybin $probe, 0x07fc0000",'WReg MSP, 0x07fc3ff0',('SetPC 0x{0:X}' -f $pc),'g','sleep 300','mem32 0x07fc4000,0x10')
do{
    $speed=@(2000,5000,1000,4000)[$attempt++%4]
    try{$out=Invoke-Link $commands -SpeedKHz $speed}catch{continue}
    if(($out -match 'Verify successful') -and ($out -match '^07FC4000 = 424F4F54 00A14013 ') -and ($out -match '^07FC4020 = 00007530 .* 01900100 07FC012C')){
        $ok=$true
        $out | Set-Content "$dir/reconnected.log"
        break
    }
}while([datetime]::UtcNow -lt $until)
if(!$ok){throw 'No verified DA14585 board on SWD before timeout'}
& "$PSScriptRoot/run.ps1" -KeepCalendar:$KeepCalendar
if($KeepCalendar){Start-Sleep -Seconds 3}else{Start-Sleep -Seconds 41}
& "$PSScriptRoot/status.ps1" -TimeoutSec 32
