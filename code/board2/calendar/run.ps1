param([switch]$KeepCalendar,[switch]$Parked)
. "$PSScriptRoot/../link.ps1"
$folder=$PSScriptRoot
$bin="$folder/live.bin".Replace('\','/')
$b=[IO.File]::ReadAllBytes($bin)
$pc=[BitConverter]::ToUInt32($b,4)
if([BitConverter]::ToUInt32($b,0) -ne 0x07fc7ff0 -or $pc -lt 0x07fc0001 -or $pc -ge 0x07fc0000+$b.Length -or $b.Length -gt 0x7000){throw 'Invalid RAM vectors'}
# A previous RAM clock idles on XTAL32K, too slow for the normal debug speed.
# Only reset after the panel has finished its refresh and gone to sleep.
for($i=0;!$Parked -and $i -lt 90;$i++){
    try{
        $status=Invoke-Link @('mem32 0x07fc8000,1','mem16 0x5000000a,1') -SpeedKHz @(50,2000,5000)[$i%3]
    }catch{if($i -eq 89){throw};continue}
    if($status -match '^07FC8000 = 44524157'){Start-Sleep -Seconds 1; continue}
    if($status -match '^5000000A = 0026'){
        try{$null=Invoke-Link @('h','r','h') -SpeedKHz 50}catch{if($i -eq 89){throw};continue}
    }
    break
}
if($i -ge 90){throw 'Display still busy'}
# Keep PC outside the incoming program if the debug probe resumes on close.
for($i=0;!$Parked -and $i -lt 60;$i++){
    try{
        $park=Invoke-Link @('h','w2 0x50003300, 8','w4 0x07fc81f0, 0xe7fee7fe','SetPC 0x07fc81f1','mem32 0x07fc81f0,1') -SpeedKHz @(2000,5000)[$i%2]
        if($park -match '^07FC81F0 = E7FEE7FE'){break}
    }catch{if($i -eq 59){throw}}
}
if(!$Parked -and !($park -match '^07FC81F0 = E7FEE7FE')){throw 'Failed to park CPU'}
# Avoid restarting a large download after an intermittent SWD transfer error.
# Only write aligned words inside this image; require full byte-for-byte verification.
$check="$folder/check.bin".Replace('\','/')
if ($b.Length%4) {throw 'Unaligned image'}
$verified=$false
for($attempt=0;$attempt -lt 1200;$attempt++){
    try{
        $speed=@(5000,2000,4000,5000,8000,1000,6000,5000,3000,4000)[$attempt%10]
        $readback=Invoke-Link @('h',("savebin $check, 0x07fc0000, 0x{0:X}" -f $b.Length)) -SpeedKHz $speed
        if(!($readback -match 'Reading .*into file\.\.\.O.K.')){continue}
        $actual=[IO.File]::ReadAllBytes($check)
        if($actual.Length -ne $b.Length){continue}
        $writes=@(for($j=0;$j -lt $b.Length;$j+=4){
            $v=[BitConverter]::ToUInt32($b,$j)
            if([BitConverter]::ToUInt32($actual,$j) -ne $v){
                'w4 0x{0:X8}, 0x{1:X8}' -f (0x07fc0000+$j),$v
            }
        })
        "Remaining words: $($writes.Count) at $speed kHz"|Set-Content "$folder/progress.log"
        if(!$writes.Count){$verified=$true;break}
        $null=Invoke-Link (@('h')+$writes) -SpeedKHz $speed
    }catch{if($attempt -eq 1199){throw}}
}
if(!$verified){throw 'Incomplete RAM image'}
# Reset clears stale exception state before we verify and start the new vectors.
$commands=@('r','h',"verifybin $bin, 0x07fc0000",'WReg XPSR, 0x01000000','WReg MSP, 0x07fc7ff0',('SetPC 0x{0:X}' -f $pc),'g','sleep 1800','mem32 0x07fc8000,4')
for($i=0;$i -lt 50;$i++){
    try{$log=Invoke-Link $commands;if(($log -match 'Verify successful') -and ($log -match '^07FC8000 = 54494D45')){break}}catch{if($i -eq 49){throw}}
}
if(!($log -match 'Verify successful') -or !($log -match '^07FC8000 = 54494D45')){throw 'Calendar not running'}
# Do not timestamp before downloading. The board runs on its own after this.
for($i=0;$i -lt 10;$i++){
    $At=Get-Date
    $days=($At.Date-[datetime]'2025-01-01').Days
    if($days -lt 0 -or $At.Year -gt 2051){throw 'Date outside HMCLOCK table'}
    $stamp=2147483648L+65536*$days+256*$At.Hour+$At.Minute
    $sync=$At.Second*1000+$At.Millisecond
    if(!$KeepCalendar){$sync+=2147483648L}
    try{
        $log=Invoke-Link @(('w4 0x07fc802c, 0x{0:X8}' -f $sync),('w4 0x07fc8030, 0x{0:X8}' -f $stamp),'sleep 220','mem32 0x07fc8000,0x18')
    }catch{
        try{$log=Invoke-Link @('mem32 0x07fc8000,0x18')}catch{throw 'Time write uncertain. Check the panel before restarting.'}
    }
    if($log -match '^07FC8000 = (44524157|444F4E45|BAD0)'){break}
}
$At.ToString('yyyy-MM-dd HH:mm:ss.fff')
$log -match '^07FC80' | Tee-Object "$folder/live.log"
if(!($log -match '^07FC8000 = (44524157|444F4E45)')){throw 'Calendar did not start refreshing'}
