# Read the running clock without halting it. 50 kHz works with SYS_CLK on XTAL32K.
param([int]$TimeoutSec=8)
. "$PSScriptRoot/../link.ps1"
$deadline=(Get-Date).AddSeconds($TimeoutSec)
do {
    try{
        $sample=Invoke-Link @('mem32 0x07fc8000,0x18','mem16 0x5000000a,1','mem16 0x50003040,1') -SpeedKHz 50
    }catch{continue}
    $rows=@($sample -match '^07FC80[0-5]0 = ')
    if($rows.Count -ne 6){continue}
    $v=@(foreach($row in $rows){
        foreach($word in (($row -split ' = ')[1].Trim() -split '\s+')){
            [Convert]::ToUInt32($word,16)
        }
    })
    if($v.Count -ne 24){continue}
    if($rows[0] -match '^07FC8000 = BAD0'){throw $rows[0]}
    if($v[0] -eq 0x444f4e45 -and $v[20] -gt 0 -and $v[6] -le 3 -and $v[15] -eq 0){
        $mode=@('Full','Clock','Units','Clean')[$v[6]]
        $sample -match '^07FC80|^5000' | Set-Content "$PSScriptRoot/status.log"
        [pscustomobject]@{
            Date=$v[13]
            Time=('{0:00}:{1:00}' -f ($v[21] -shr 8),($v[21] -band 255))
            Updates=$v[20]
            Mode=$mode
            PlaneBytes=$v[8]
            BusyMs=$v[10]
            Ticks=$v[16]
            SlowClock=[bool]($sample -match '^5000000A = 0026')
            PanelOff=[bool]($sample -match '^50003040 = [0-9A-F]{3}[0-7]')
        }
        return
    }
    Start-Sleep -Milliseconds 500
}while((Get-Date) -lt $deadline)
throw 'Could not confirm a completed RAM clock update'
