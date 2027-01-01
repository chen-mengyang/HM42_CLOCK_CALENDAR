param([switch]$Resident)
. "$PSScriptRoot/link.ps1"
if (-not ('HM42Checksum' -as [type])) {
    Add-Type 'public static class HM42Checksum {public static uint Hash(byte[] a){uint h=2166136261;foreach(byte b in a) h=unchecked((h^b)*16777619);return h;}}'
}
$id=Invoke-Link @('mem8 0x50003200,4')
$id -match 'VTref|^50003200'
if (!($id -match '^50003200 =\s+35 38 35')){throw 'Expected DA14585'}
$meta=if($Resident){(Invoke-Link @('mem32 0x07fc4000,0x10')) -match '^07FC40'}else{Start-Ram 'read' 300}
$meta
if ($meta[0] -notmatch '^07FC4000 = (?:424F4F54|524400..) ([0-9A-F]{8})'){throw 'Reader not ready'}
$jedec=[Convert]::ToUInt32($Matches[1],16)
$exp=$jedec -band 255
if($exp -lt 18 -or $exp -gt 21){throw 'Unexpected flash capacity'}
$parts=1 -shl ($exp-15)
$dest="$dir/backup_$(Get-Date -Format yyyyMMdd_HHmmss)"
New-Item -ItemType Directory $dest | Out-Null
$meta | Set-Content "$dest/metadata.txt"
$block="$dest/block.bin".Replace('\','/')
$out=[IO.MemoryStream]::new()
try {
    foreach($i in 1..$parts){
        $ok=$false
        foreach($retry in 1..4){
            $a=@()
            if($retry -eq 1){$a+=('w4 0x07fc4008, 0x{0:x}' -f $i)}
            $a+=@('sleep 1600','h','mem32 0x07fc4000,4')
            foreach($j in 5..12){$a+=("savebin $block$j, 0x07fc{0:x}000, 0x1000" -f $j)}
            $a+='g'
            try {$log=Invoke-Link $a} catch { if($retry -eq 4){throw}; Invoke-Link @("g") | Out-Null; continue }
            $line=@($log -match '^07FC4000 = ')[0]
            if ($line -match ('^07FC4000 = 5244{0:X4} \w+ 00000000 ([0-9A-F]+)' -f $i)){
                $sum=[Convert]::ToUInt32($Matches[1],16)
                $b=[byte[]]::new(32768);foreach($j in 5..12){[IO.File]::ReadAllBytes("$block$j").CopyTo($b,4096*($j-5))}
                if($b.Length -eq 32768 -and [HM42Checksum]::Hash($b) -eq $sum){
                    $out.Write($b,0,$b.Length); $ok=$true; break
                }
            }
        }
        if(!$ok){throw "Block $i incomplete: $line"}
        $line | Add-Content "$dest/metadata.txt"
    }
    $b=$out.ToArray()
    if($b.Length -ne (1 -shl $exp) -or [BitConverter]::ToString($b,0x39000,16) -ne ((($meta[1] -split ' = ')[1].Trim() -split ' ' | ForEach-Object {[BitConverter]::ToString([BitConverter]::GetBytes([Convert]::ToUInt32($_,16)))}) -join '-')){throw 'Configuration mismatch'}
    [IO.File]::WriteAllBytes("$dest/flash.bin",$b)
    Get-FileHash "$dest/flash.bin" | Format-List | Out-String | Tee-Object "$dest/sha256.txt"
    foreach($j in 5..12){Remove-Item -LiteralPath "$block$j"}
}finally{$out.Dispose()}
