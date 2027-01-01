param([string]$Image='out/hm42.bin',[int]$Wait=1000)
. "$PSScriptRoot/../link.ps1"
$bin=(Resolve-Path "$PSScriptRoot/$Image").Path.Replace('\','/')
$b=[IO.File]::ReadAllBytes($bin)
$pc=[BitConverter]::ToUInt32($b,4)
$sp=[BitConverter]::ToUInt32($b,0)
if($sp -lt 0x07fc3000 -or $sp -gt 0x07fd7000 -or $pc -lt 0x07fc0001 -or $pc -ge 0x07fc0000+$b.Length -or $b.Length -gt 0x10000 -or $b.Length%4){throw 'Invalid RAM vectors'}
$read="$PSScriptRoot/out/check.bin".Replace('\','/')
$verified=$false
$speeds=@(5000,8000,3000,4000,5000,2000,1000,6000)
$launch=@("verifybin $bin, 0x07fc0000",'WReg XPSR, 0x01000000',('WReg MSP, 0x{0:X}' -f $sp),('SetPC 0x{0:X}' -f $pc),'g')
# Freeze the application between debug sessions; GATT/SRAM is otherwise mutable.
$parked=$false
for($i=0;$i -lt 620;$i++){
    try{
        $o=Invoke-Link @('r','h','w2 0x50003300, 8','w4 0x07fd2000, 0xe7feb672','SetPC 0x07fd2001','g','sleep 5','h','mem32 0x07fd2000,1') -SpeedKHz $speeds[$i%8]
        if(($o -match '^07FD2000 = E7FEB672') -and ($o -match '^PC = 07FD2002')){$parked=$true;break}
    }catch{}
}
if(!$parked){throw 'SWD offline'}
if(!$verified){
    for($i=0;$i -lt 2200;$i++){
        $speed=$speeds[$i%8]
        try{
            $o=Invoke-Link @('h',("savebin $read, 0x07fc0000, 0x{0:X}" -f $b.Length)) -SpeedKHz $speed
            if(!($o -match 'into file\.\.\.O.K.')){continue}
            $got=[IO.File]::ReadAllBytes($read)
            if($got.Length -ne $b.Length){continue}
            $writes=@(for($j=0;$j -lt $b.Length;$j+=4){
                $v=[BitConverter]::ToUInt32($b,$j)
                if([BitConverter]::ToUInt32($got,$j) -ne $v){'w4 0x{0:X8}, 0x{1:X8}' -f (0x07fc0000+$j),$v}
            })
            "Remaining words $($writes.Count)" | Set-Content "$PSScriptRoot/out/progress.log"
            if($writes.Count){$null=Invoke-Link (@('h')+$writes) -SpeedKHz $speed;continue}
            $o=Invoke-Link (@('h',$launch[0],'r','h')+$launch[1..4]) -SpeedKHz $speed
            if($o -match 'Verify successful'){$verified=$true;break}
        }catch{}
    }
}
if(!$verified){throw 'RAM image could not be verified'}
$o|Set-Content "$PSScriptRoot/out/start.log"
Get-Date
"RAM verified and started $Image"
Start-Sleep -Milliseconds $Wait
