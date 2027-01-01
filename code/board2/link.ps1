$ErrorActionPreference='Stop'
$dir=$PSScriptRoot
function Invoke-Link([string[]]$lines, [int]$SpeedKHz=5000) {
    $cmd="$dir/job.jlink"
    @('si SWD',"speed $SpeedKHz",'device DA14585','connect')+$lines+@('q') | Set-Content $cmd -Encoding ascii
    $log= & "$dir/../../tools/renesas_link/ARM/Segger/JLink.exe" -NoGui 1 -ExitOnError 1 -CommanderScript $cmd
    $log | Set-Content "$dir/last.log"
    if($LASTEXITCODE -ne 0 -or !($log -match 'Cortex-M0 identified') -or $log -match 'Error occurred|Cannot connect|Could not read memory'){throw ($log[-9..-1] -join [Environment]::NewLine)}
    $log
}
function Start-Ram([string]$target,[int]$wait=200) {
    $b=[IO.File]::ReadAllBytes("$dir/$target.bin")
    $bin="$dir/$target.bin".Replace('\','/')
    $pc=[BitConverter]::ToUInt32($b,4)
    $sp=[BitConverter]::ToUInt32($b,0)
    if($sp -ne 0x07fc3ff0 -or $pc -lt 0x07fc0001 -or $pc -gt (0x07fc0000+$b.Length) -or $b.Length -gt 0x3800){throw 'Bad image'}
    $log=Invoke-Link @('h',"loadbin $bin, 0x07fc0000","verifybin $bin, 0x07fc0000",('WReg MSP, 0x{0:X}' -f $sp),('SetPC 0x{0:X}' -f $pc),'g',"sleep $wait",'mem32 0x07fc4000,0x10')
    if(!($log -match 'Verify successful')){throw 'Failed RAM verify'}
    $log -match '^07FC40'
}
