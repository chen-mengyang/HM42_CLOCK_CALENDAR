param([switch]$Commit)
. "$PSScriptRoot/../link.ps1"
$expected=(Get-Content "$PSScriptRoot/out/slot.h" -First 1).Split(' ')[2].Substring(2,8).ToUpperInvariant()
$old=(Get-Content "$PSScriptRoot/out/slot.h" -Last 1).Split(' ')[2].Substring(2,8).ToUpperInvariant()
$read=@('mem32 0x07fcf000,0x14')
function Read-InstallerState {
    for($i=0;$i -lt 45;$i++){
        try{
            $out=Invoke-Link $read -SpeedKHz @(5000,3000,8000,2000)[$i%4]
            $rows=@($out -match '^07FCF0')
            if($rows.Count -eq 5 -and $rows[0] -match "^07FCF000 = [0-9A-F]{8} 00A14013 [0-9A-F]{8} $expected"){return $rows}
        }catch{}
    }
    throw 'No matching writer in RAM. No further commands sent.'
}
$state=Read-InstallerState
$state
if(!$Commit){return}
if($state[0] -match ' = (444F4E45|53414D45) '){return}
if($state[0] -notmatch ' = 52454144 ' -or $state[1] -notmatch ' = 19EC87F8 F20F02E7 07661A74 4AB90BAC' -or $state[2] -notmatch " = $old "){throw 'Unexpected board or existing image'}
$hash=(Get-FileHash "$PSScriptRoot/../stock_board2/flash.bin").Hash
if($hash -ne '8445CF45CE9DD3283694E54360835AA7A1B1FEF66A7931ADBBADD6EFF07D5A6A'){throw 'Incorrect backup'}
$state|Set-Content "$PSScriptRoot/out/preflight.log"
# Single commit request. If the SWD transport drops, wait before sampling.
try{$null=Invoke-Link @("w4 0x07fcf040, 0x$expected",'w4 0x07fcf03c, 0x534C4F54')}catch{Write-Warning 'Command delivery uncertain. Waiting for readback.'}
Start-Sleep -Seconds 18
for($i=0;$i -lt 30;$i++){
    $state=Read-InstallerState
    if($state[0] -match ' = (444F4E45|BAD0....|52454144) '){break}
    Start-Sleep -Seconds 2
}
$state|Tee-Object "$PSScriptRoot/out/commit.log"
if($state[0] -notmatch ' = 444F4E45 ' -or $state[2] -notmatch " $expected " -or $state[3] -notmatch ' = 4AB90BAC '){throw 'Not confirmed. Do not send another command without checking status.'}
