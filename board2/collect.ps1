. "$PSScriptRoot/link.ps1"
if (-not ('HM42Checksum' -as [type])) {
    Add-Type 'public static class HM42Checksum {public static uint Hash(byte[] a){uint h=2166136261;foreach(byte b in a) h=unchecked((h^b)*16777619);return h;}}'
}
$dest="$dir/stock_board2"
New-Item -ItemType Directory -Force $dest | Out-Null
if(Test-Path "$dest/flash.bin"){throw 'Already archived'}
$base=$dest.Replace('\','/')
for($pass=0;$pass -lt 8;$pass++){
    $cmd=@('h','g','sleep 200','mem32 0x07fc4000,0x10')
    foreach($i in 1..16){
        if(Test-Path "$dest/ok$i"){continue}
        $cmd+=@(('w4 0x07fc4008, 0x{0:X}' -f $i),'sleep 950','h','mem32 0x07fc4000,4')
        foreach($j in 5..12){$cmd+=("savebin $base/data$i-$j, 0x07fc{0:x}000, 0x1000" -f $j)}
        $cmd+='g'
    }
    if($cmd.Count -eq 3){break}
    try { $null=Invoke-Link $cmd } catch {Write-Host $_}
    $log=Get-Content "$dir/last.log"
    $log|Set-Content "$dest/pass$pass.log"
    foreach($i in 1..16){
        if(Test-Path "$dest/ok$i"){continue}
        $line=@($log -match ('^07FC4000 = 5244{0:X4} 00A14013 00000000' -f $i))[-1]
        if(!$line){continue}
        $sum=[Convert]::ToUInt32(($line.Trim() -split ' ')[-1],16)
        $b=[byte[]]::new(32768)
        foreach($j in 5..12){
            $part="$dest/data$i-$j"
            if(!(Test-Path $part) -or (Get-Item $part).Length -ne 4096){break}
            [IO.File]::ReadAllBytes($part).CopyTo($b,4096*($j-5))
        }
        if([HM42Checksum]::Hash($b) -eq $sum){[IO.File]::WriteAllBytes("$dest/ok$i",$b);Write-Host "verified $i"}
    }
}
$file=[byte[]]::new(524288)
foreach($i in 1..16){[IO.File]::ReadAllBytes("$dest/ok$i").CopyTo($file,32768*($i-1))}
if($file[0x39000] -ne 3 -or $file[0x3a00a] -ne 0x90){throw 'Mismatch'}
[IO.File]::WriteAllBytes("$dest/flash.bin",$file)
Get-FileHash "$dest/flash.bin" | Format-List | Out-String | Tee-Object "$dest/sha256.txt"
