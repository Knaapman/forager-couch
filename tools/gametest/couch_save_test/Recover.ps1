# Offline only. Prepare a partner record from two explicitly chosen copies.
# No registry, Steam, game, profile discovery or in-place replacement.
[CmdletBinding(DefaultParameterSetName='Prepare')]
param(
    [Parameter(Mandatory=$true, ParameterSetName='Prepare')][string]$Previous,
    [Parameter(Mandatory=$true, ParameterSetName='Prepare')][string]$Current,
    [Parameter(Mandatory=$true, ParameterSetName='Prepare')][string]$DestinationDirectory,
    [Parameter(Mandatory=$true, ParameterSetName='Test')][switch]$SelfTest
)
$ErrorActionPreference='Stop'

function Read-CouchPartnerBlock([string[]]$lines,[int]$start) {
    if($start -ge $lines.Count){throw 'Missing seat.'}
    $fields=$lines[$start] -split ' '
    if($fields.Count -ne 12 -or $fields[0] -cne 'v1' -or
       $fields[11] -notmatch '^[0-9]{1,4}$' -or [int]$fields[11] -gt 4096) {
        throw 'Unknown partner format.'
    }
    $values=foreach($number in $fields[1..10]){
        $v=[double]::Parse($number,[Globalization.NumberStyles]::Float,[Globalization.CultureInfo]::InvariantCulture)
        if([double]::IsInfinity($v) -or [double]::IsNaN($v)) {throw 'Bad partner stats.'}
        $v
    }
    if($values[0] -lt 0 -or $values[0] -gt $values[1] -or $values[1] -lt 1 -or $values[1] -gt 10000 -or
       $values[2] -lt 0 -or $values[2] -gt $values[3] -or $values[3] -lt 1 -or $values[3] -gt 100000 -or
       [Math]::Abs($values[4]) -ge 1000000 -or [Math]::Abs($values[5]) -ge 1000000 -or
       $values[6] -gt 65535 -or $values[7] -lt 1 -or $values[7] -gt 10000 -or $values[8] -gt 2147483647 -or
       $values[9] -gt 3 -or ($fields[7..10] -notmatch '^[0-9]+$')) {throw 'Bad partner stats.'}
    $seen=@{}
    $at=$start+1
    $end=$at+[int]$fields[11]
    if($end -ge $lines.Count){throw 'Truncated item record.'}
    while($at -lt $end) {
        if($lines[$at] -notmatch '^([0-9]+) ([1-9][0-9]*)$' -or [int]$Matches[1] -gt 65535 -or
           [int]$Matches[2] -le 0 -or $seen.ContainsKey([int]$Matches[1])) {throw 'Bad item record.'}
        $seen[[int]$Matches[1]]=$true
        $at++
    }
    if($lines[$at] -cmatch '^personal ([1-9][0-9]*) ([0-9]+)$'){
        if([int]$Matches[1] -gt 10000 -or [int]$Matches[2] -gt 10*[int]$Matches[1]) {throw 'Bad personal XP.'}
        $at++
    }
    return $at
}

function Read-CouchPartnerCopy([string]$Path, [bool]$RequireStamp) {
    $file=Get-Item -LiteralPath $Path
    $party=$file.Name.StartsWith('party-')
    $limit=if($party){393472}else{131072}
    if($file.PSIsContainer -or ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
       $file.Length -le 0 -or $file.Length -gt $limit) { throw 'Expected a regular partner file.' }
    $name=[regex]::Match($file.Name,'^(?:player2|party)-([1-9][0-9]*)-([0-9]{1,2})-[0-9]+(?:-W[0-9]+(?:-[0-9]+)?)?\.txt(\.previous)?$')
    if(!$RequireStamp -and !$name.Success) {
        $name=[regex]::Match($file.Name,'^(?:party-)?recovery-([1-9][0-9]*)-([0-9]{1,2})-[0-9]+-[0-9]+\.txt$')
    }
    if(!$name.Success -or ($RequireStamp -and $name.Groups[3].Success)) {
        throw 'Use an account-specific partner filename. Current must be the new primary.'
    }
    $lines=([IO.File]::ReadAllText($file.FullName).TrimEnd() -split '\r?\n')
    if($lines.Count -lt 2 -or $lines[-1] -cne 'end') { throw 'Incomplete partner record.' }
    if($party){
        if($lines[0] -cne 'party-v1'){throw 'Unknown party format.'}
        $at=1
        foreach($seat in 2,3,4) {
            if($lines[$at] -cne "seat $seat"){throw 'Missing or out-of-order guest.'}
            $at=Read-CouchPartnerBlock $lines ($at+1)
            if($lines[$at] -cne 'end'){throw 'Incomplete seat or unexpected nested world.'}
            ++$at
        }
    } else {
        $at=Read-CouchPartnerBlock $lines 0
    }
    $body=$lines[0..($at-1)] -join [char]10
    $world=''
    if($lines[$at] -cmatch '^world ([1-9][0-9]*)$'){
        if([uint64]$Matches[1] -eq 0) {throw 'Bad world stamp.'}
        $world=$lines[$at++]
    }
    if($at -ne $lines.Count-1 -or ($RequireStamp -and !$world)) {throw 'Malformed or unpaired target.'}
    return @{ Party=$party; Limit=$limit; Body=$body; World=$world; Name=$file.Name; Owner=$name.Groups[1].Value; Slot=$name.Groups[2].Value }
}

function New-CouchPartnerCopy([string]$Old, [string]$Template, [string]$OutputFolder) {
    $a=Read-CouchPartnerCopy $Old $false
    $b=Read-CouchPartnerCopy $Template $true
    if($a.Party -ne $b.Party){throw 'Use two party files or two single-partner files.'}
    if($a.Owner -ne $b.Owner -or $a.Slot -ne $b.Slot) {throw 'Account or slot mismatch.'}
    $folder=Get-Item -LiteralPath $OutputFolder
    if(!$folder.PSIsContainer -or ($folder.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw 'Choose a regular folder for the result.'
    }
    $target=Join-Path $folder.FullName $b.Name
    $bytes=[Text.Encoding]::ASCII.GetBytes(($a.Body,$b.World,'end','' -join [char]10))
    if($bytes.Length -gt $b.Limit) {throw 'Record too large.'}
    $stream=[IO.File]::Open($target,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    try { $stream.Write($bytes,0,$bytes.Length); $stream.Flush($true) }
    finally { $stream.Dispose() }
    $result=Read-CouchPartnerCopy $target $true
    if($result.Body -cne $a.Body -or $result.World -cne $b.World){throw 'Readback failed.'}
    return $target
}

if(!$SelfTest){
    $path=New-CouchPartnerCopy $Previous $Current $DestinationDirectory
    Write-Output "Prepared $path"
    Write-Output 'Verify the source and current world yourself. Only the account and slot can be checked automatically.'
    return
}

# Disposable generated records only.
$test=Join-Path ([IO.Path]::GetTempPath()) ('couch-recovery-'+[Guid]::NewGuid().ToString('N'))
$folder=New-Item -Path $test -ItemType Directory
$destination=New-Item -Path (Join-Path $test 'result') -ItemType Directory
$old=Join-Path $test 'recovery-111-3-12345-456.txt'
$currentFile=Join-Path $test 'player2-111-3-123456-W666-1.txt'
$other=Join-Path $test 'player2-222-3-123456.txt.previous'
$elsewhere=Join-Path $test 'player2-111-4-123456.txt'
$bad=Join-Path $test 'player2-111-3-123456.txt'
$result=Join-Path $destination.FullName ([IO.Path]::GetFileName($currentFile))
$partyOld=Join-Path $test 'party-recovery-111-3-12345-456.txt'
$partyCurrent=Join-Path $test 'party-111-3-123456-W666-1.txt'
$partyResult=Join-Path $destination.FullName ([IO.Path]::GetFileName($partyCurrent))
try {
    $a='v1 1 4 25 100 8 9 114 4 1 0 1','54 901','personal 1 0','end','' -join [char]10
    $b='v1 3 3 100 100 0 0 114 1 0 0 0','world 18446744073709551614','end','' -join [char]10
    foreach($name in $old,$other,$elsewhere) {[IO.File]::WriteAllText($name,$a)}
    [IO.File]::WriteAllText($currentFile,$b)
    [IO.File]::WriteAllText($bad,$a.Replace('901','-1'))
    foreach($wrong in $other,$elsewhere,$bad){
        $rejected=$false
        try { New-CouchPartnerCopy $wrong $currentFile $destination.FullName | Out-Null }
        catch { $rejected=$true }
        if(!$rejected -or (Test-Path -LiteralPath $result)){throw 'Invalid record accepted.'}
    }
    $created=New-CouchPartnerCopy $old $currentFile $destination.FullName
    $rejected=$false
    try { New-CouchPartnerCopy $old $currentFile $destination.FullName | Out-Null }
    catch { $rejected=$true }
    if(!$rejected -or $created -ne $result -or [IO.File]::ReadAllText($old) -cne $a -or
       [IO.File]::ReadAllText($currentFile) -cne $b -or
       [IO.File]::ReadAllText($result) -cne $a.Replace('end',('world 18446744073709551614'+[char]10+'end'))) {
        throw 'Input preservation, readback or overwrite protection failed.'
    }
    Write-Output 'PASS manual partner migration, owner and slot checks, malformed input, no overwrite'
    $body="party-v1`nseat 2`n"+$a+"seat 3`n"+$a+"seat 4`n"+$a
    $newBody=$body.Replace('54 901','54 1')
    [IO.File]::WriteAllText($partyCurrent,$newBody+"world 888`nend`n")
    foreach($wrong in $body.Replace('seat 3','seat 2'),$body.Replace('54 901','54 0'),$body.Replace('end',"world 111`nend")) {
        [IO.File]::WriteAllText($partyOld,$wrong+"end`n")
        $rejected=$false
        try { New-CouchPartnerCopy $partyOld $partyCurrent $destination.FullName | Out-Null }
        catch { $rejected=$true }
        if(!$rejected -or (Test-Path -LiteralPath $partyResult)){throw 'Invalid party accepted.'}
    }
    $rejected=$false
    try { New-CouchPartnerCopy $old $partyCurrent $destination.FullName | Out-Null }
    catch { $rejected=$true }
    if(!$rejected -or (Test-Path -LiteralPath $partyResult)){throw 'Mixed profiles accepted.'}
    [IO.File]::WriteAllText($partyOld,$body+"end`n")
    $created=New-CouchPartnerCopy $partyOld $partyCurrent $destination.FullName
    if($created -ne $partyResult -or [IO.File]::ReadAllText($partyResult) -cne ($body+"world 888`nend`n")) {
        throw 'Party recovery mismatch.'
    }
    Write-Output 'PASS all three guests recovered together, mixed profiles and malformed parties rejected'
} finally {
    foreach($entry in $old,$currentFile,$other,$elsewhere,$bad,$result,$partyCurrent,$partyOld,$partyResult){
        if(Test-Path -LiteralPath $entry -PathType Leaf){ Remove-Item -LiteralPath $entry }
    }
    [IO.Directory]::Delete($destination.FullName)
    [IO.Directory]::Delete($folder.FullName)
}
