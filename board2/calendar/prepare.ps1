param([datetime]$At=(Get-Date))
. "$PSScriptRoot/../link.ps1"
$folder=$PSScriptRoot
$bin="$folder/calendar.bin".Replace('\','/')
$b=[IO.File]::ReadAllBytes($bin)
$pc=[BitConverter]::ToUInt32($b,4)
if([BitConverter]::ToUInt32($b,0) -ne 0x07fc7ff0 -or $pc -lt 0x07fc0001 -or $pc -ge 0x07fc0000+$b.Length -or $b.Length -gt 0x7000){throw 'Invalid RAM vectors'}
$days=($At.Date-[datetime]'2025-01-01').Days
if($days -lt 0 -or $At.Year -gt 2051){throw 'Date outside HMCLOCK table'}
$stamp=2147483648L+65536*$days+256*$At.Hour+$At.Minute
# Avoid restarting a large download after an intermittent SWD transfer error.
# Only write aligned words inside this image; require full byte-for-byte verification.
$check="$folder/check.bin".Replace('\','/')
if ($b.Length%4) {throw 'Unaligned image'}
$verified=$false
for($attempt=0;$attempt -lt 110;$attempt++){
    try{
        $readback=Invoke-Link @('h',("savebin $check, 0x07fc0000, 0x{0:X}" -f $b.Length))
        if(!($readback -match 'Reading .*into file\.\.\.O.K.')){continue}
        $actual=[IO.File]::ReadAllBytes($check)
        if($actual.Length -ne $b.Length){continue}
        $writes=@(for($j=0;$j -lt $b.Length;$j+=4){
            $v=[BitConverter]::ToUInt32($b,$j)
            if([BitConverter]::ToUInt32($actual,$j) -ne $v){
                'w4 0x{0:X8}, 0x{1:X8}' -f (0x07fc0000+$j),$v
            }
        })
        Write-Verbose "Remaining words: $($writes.Count)"
        if(!$writes.Count){$verified=$true;break}
        $null=Invoke-Link (@('h')+$writes)
    }catch{if($attempt -eq 109){throw}}
}
if(!$verified){throw 'Incomplete RAM image'}
$commands=@('h',"verifybin $bin, 0x07fc0000",'WReg MSP, 0x07fc7ff0',('SetPC 0x{0:X}' -f $pc),'g','sleep 250','mem32 0x07fc8000,4')
for($i=0;$i -lt 12;$i++){
    try{$log=Invoke-Link $commands;if($log -match '^07FC8000 = 54494D45'){break}}catch{if($i -eq 11){throw}}
}
if(!($log -match '^07FC8000 = 54494D45')){throw 'Calendar not running'}
for($i=0;$i -lt 10;$i++){
    try{
        $log=Invoke-Link @(('w4 0x07fc8030, 0x{0:X8}' -f $stamp),'sleep 500','mem32 0x07fc8000,0x10')
        if($log -match '^07FC8000 = (50524556|BAD0)'){break}
    }catch{if($i -eq 9){throw}}
}
$log -match '^07FC80' | Tee-Object "$folder/frame.log"
if(!($log -match '^07FC8000 = 50524556')){throw 'No rendered frame'}
$info=(@($log -match '^07FC8030 = ')[-1].Trim() -split '\s+')
$lc=[Globalization.ChineseLunisolarCalendar]::new()
$ly=$lc.GetYear($At); $lm=$lc.GetMonth($At); $leap=$lc.GetLeapMonth($ly)
if($leap -and $lm -ge $leap){$lm=($lm-1)+128*[int]($lm -eq $leap)}
$ld=$lc.GetDayOfMonth($At)
if([Convert]::ToUInt32($info[2],16) -ne $stamp -or [Convert]::ToUInt32($info[3],16) -ne [int]$At.ToString('yyyyMMdd') -or [Convert]::ToUInt32($info[4],16) -ne $ly*65536+$lm*256+$ld -or $info[5] -ne '00000000'){throw 'Calendar verification failed'}
"Verified $At lunar $ly-$lm-$ld"
