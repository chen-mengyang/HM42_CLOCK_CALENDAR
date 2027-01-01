. "$PSScriptRoot/link.ps1"
for($attempt=1;$attempt -le 6;$attempt++){
    try {$diag=Start-Ram 'panel' 2000; break}
    catch {if($attempt -eq 6){throw}; Start-Sleep -Milliseconds 400}
}
$diag | Tee-Object "$dir/panel_log.txt"
if($diag[0] -notmatch '^07FC4000 = 52445931 '){throw 'No verified panel handshake; refresh skipped'}
$activation=Invoke-Link @('w4 0x07fc4020, 0x474f3432','sleep 1000','mem32 0x07fc4000,0x10')
$activation -match '^07FC40' | Tee-Object "$dir/panel_log.txt" -Append
for($i=0;$i -lt 32;$i++){
    if($i -eq 0){Start-Sleep -Seconds 35}else{Start-Sleep -Seconds 2}
    try {$sample=Invoke-Link @('mem32 0x07fc4000,0x10')} catch {continue}
    $sample -match '^07FC40' | Tee-Object "$dir/panel_log.txt" -Append
    if($sample -match '^07FC4000 = (444F4E45|BAD0....|49444C45) '){break}
}
if(!($sample -match '^07FC4000 = 444F4E45 ')){throw 'Refresh not confirmed; check panel_log.txt'}
