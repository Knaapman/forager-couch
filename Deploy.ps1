param([switch]$Uninstall, [switch]$Rollback)
$ErrorActionPreference = 'Stop'

function Get-CouchHashes {
    @{
        Previous = '083DE21617764FEC2B8FAB2198AAFD804E6781482D325863B5A3124A11BF41A5'
        PartyAlpha9 = '472661B1B1E2CA01D385E5BB8C7973A27F7774FB47A357B12EFF4A77EF530866'
        PartyAlpha8 = '91AF003F64FE2BC98F26B1F192BE6465342EEE6632E0F49398539B19A3D572F9'
        PartyAlpha7 = 'AA71CA6D268ABA5B7BA953873E5E44470EC0CE0DE2E32BD1AD12B48A4D7F06DB'
        PartyAlpha6 = 'F2229EA622192F1045F148E7F0FA4CAD2C473EC566DA3476CAAD160447A022A5'
        PartyAlpha5 = '86B1F8F0080DDD86CDE53B65DEC9E46A53255FB09169DF7DEF9F17EF9ACDAAD6'
        PartyAlpha4 = 'A080C6A6BE19AE5207793B74C090E37BD10571E800B25F12B0760566D7910048'
        PartyAlpha3 = '8BBDAE57CDD4121A6E9D96B08BE9A1790FFDBBC51DAB2CEE00CD3479918620E3'
        PartyAlpha2 = 'FD8ED2114D3BB4BC927B3F2C03AE7DFEECCA432739E13C0F3BD468759AA3C2D8'
        PartyAlpha1 = 'B9761B29CF47B3C5ED70484AE5285A7BCC2FC29DF79FFCBB3C792C1C2A78724A'
        Sigils = '9F86650D0E8C15099E9BD1F7183686F9249451E7DD1E20DB5DEB8497C2255852'
        Continuity = '86B5797A004C4BEC27B1A7C21E9AF6C32EA7254FEFFF42FD24D203634050F97F'
        Review = '010B5DD76B89240B2FC9C4DAAE4FA5132002E63BEBF8CF0EA3981A66DD7A2EAA'
        Audit = 'B4CF9C0ABA6D8E9F31143BDDBB369B3EECDDA620445A4971DF2E80ADB28EB31A'
        Parity = '0801184C534CDB2D792C646CA10FCFCED47C1DBBFA3E6DBEC1E171388D749A98'
        Session = '2AEDFDC8C39237FB51D98650E49F4B09CB4ACD8B1C55C224FCF166A22A8FD0F2'
        Polish = '4AFC6E7C8B45AB57631845ED0350CB4B0AFEA6BF1100433B654FBEC9EAD34108'
        Recipes = '6827B5EAA1252F02516C61A4FD73FD097296727CB0807141AD21CFF526C0FA57'
        Cues = '2CBBDDABA68CC38AF49D104A4EC590C928EB3CFA016A26BB93AE7F7888C71F90'
        Exe = 'AD2B90F164320F646C340B0BE60AF966851DFDC74DCE366580F3DCD531853AE6'
        Data = '0F5CCBFBBD80DD7EB5F1C4FDE676C4C1F8F1DC77E24BCCE9086D8EC2B38144E8'
    }
}
function Assert-CouchClosed {
    if(Get-Process -Name Forager -ErrorAction SilentlyContinue) {
        throw 'Close Forager and try again.'
    }
}
function Find-CouchGame([string]$SteamRoot) {
    if(!$SteamRoot) { throw 'Steam installation not found.' }
    $libraries = @($SteamRoot)
    $folders = Join-Path $SteamRoot 'steamapps\libraryfolders.vdf'
    if(Test-Path -LiteralPath $folders) {
        # Steam writes UTF-8. Windows PowerShell 5 otherwise treats a
        # library name with non-ASCII characters as the local code page.
        foreach($line in Get-Content -LiteralPath $folders -Encoding UTF8) {
            if($line -match '"path"\s+"([^"]+)"') { $libraries += $Matches[1].Replace('\\','\') }
        }
    }
    $games = @{}
    foreach($library in $libraries) {
        # Libraries on disconnected drives remain in the list. Join-Path
        # can fail before Test-Path gets a chance to skip a missing drive.
        if(![IO.Path]::IsPathRooted($library)) { continue }
        $manifest = [IO.Path]::Combine($library,'steamapps\appmanifest_751780.acf')
        if(![IO.File]::Exists($manifest)) { continue }
        $acf = Get-Content -LiteralPath $manifest -Raw -Encoding UTF8
        $folder = Join-Path $library 'steamapps\common\Forager'
        if($acf -match '"appid"\s+"751780"' -and $acf -match '"installdir"\s+"Forager"' -and
           (Test-Path -LiteralPath (Join-Path $folder 'Forager.exe') -PathType Leaf)) {
            $games[(Resolve-Path -LiteralPath $folder).ProviderPath] = $acf
        }
    }
    if(!$games.Count) { throw 'Steam Forager installation not found.' }
    if($games.Count -gt 1) { throw 'More than one Steam Forager installation found. No files changed.' }
    $game = @($games.Keys)[0]
    @{ Path = $game; Manifest = $games[$game] }
}
function Get-CouchDigest([string]$Path) {
    $item = Get-Item -LiteralPath $Path -Force
    if($item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Expected a regular file. Left untouched at $Path"
    }
    $stream = [IO.File]::OpenRead($Path)
    $sha = [Security.Cryptography.SHA256]::Create()
    try { [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','') }
    finally { $stream.Dispose(); $sha.Dispose() }
}
function Get-CouchExisting([string]$Path) {
    if(Test-Path -LiteralPath $Path) { return Get-CouchDigest $Path }
    return ''
}
function Get-CouchRelease([string]$Package) {
    if(!(Test-Path -LiteralPath $Package -PathType Leaf)) {
        throw 'Compiled mod missing. Build locally or extract the entire development ZIP before running Install.cmd. The automatic source archive requires a local build.'
    }
    if(!(Test-Path -LiteralPath "$Package.sha256" -PathType Leaf)) {
        throw 'Package checksum missing. Extract the complete release ZIP again.'
    }
    $digest = Get-CouchDigest $Package
    if($digest -ne ([IO.File]::ReadAllText("$Package.sha256")).Trim()) {
        throw 'Package checksum mismatch. Extract the mod again.'
    }
    # Match the packager's lab markers in both ASCII and UTF-16LE. Read
    # bytes only. No module is loaded or run by the deployment scripts.
    $bytes = [IO.File]::ReadAllBytes($Package)
    $strings = [Text.Encoding]::ASCII.GetString($bytes).Replace([string][char]0,'')
    foreach($tag in 'COOP_DEBUG_PORT','ForagerCouchInput','LabProfiles','couch: growth study') {
        if($strings.Contains($tag)) { throw 'Test DLL detected. Install only the normal release.' }
    }
    if(!$strings.Contains('couch hooks %s') -or !$strings.Contains('GetFileVersionInfoByHandle')) {
        throw 'Package does not contain the Forager Couch release DLL.'
    }
    $digest
}
function New-CouchTemporaryName([string]$Target) {
    Join-Path ([IO.Path]::GetDirectoryName($Target)) ('.forager-couch-' + [Guid]::NewGuid().ToString('N') + '.tmp')
}
function Clear-CouchTemporary([string]$Path, [string]$Hash) {
    if(!$Path -or !$Hash) { return }
    try {
        if((Get-CouchExisting $Path) -eq $Hash) { Remove-Item -LiteralPath $Path }
    } catch { Write-Warning "Could not clean up temporary file $Path" }
}

# Each staged file is on the target volume. Moves never replace a file.
# Park the old copy until the new bytes and the receipt are verified.
function Publish-CouchFile([string]$Target, [string]$Was, [string]$Stage, [string]$Want, [scriptblock]$After) {
    if((Get-CouchExisting $Target) -ne $Was) { throw "File changed during deployment. Left untouched at $Target" }
    $parked = New-CouchTemporaryName $Target
    $moved = $false
    $placed = $false
    try {
        if($Was -ne $Want) {
            if($Was) {
                [IO.File]::Move($Target,$parked)
                $moved = $true
                if((Get-CouchDigest $parked) -ne $Was) { throw "File changed during deployment at $Target" }
            }
            if($Want) {
                [IO.File]::Move($Stage,$Target)
                $placed = $true
            }
            if((Get-CouchExisting $Target) -ne $Want) { throw "Verification failed at $Target" }
        }
        if($After) { & $After }
    } catch {
        $reason = $_.Exception.Message
        try {
            if($placed -and (Get-CouchExisting $Target) -eq $Want) { [IO.File]::Move($Target,$Stage) }
            if($moved) { [IO.File]::Move($parked,$Target) }
        } catch {
            throw "$reason Recovery was blocked. Check $Target and $parked before retrying."
        }
        throw $reason
    }
    if($moved) { Clear-CouchTemporary $parked $Was }
}
function Invoke-CouchDeployment([string]$Root, [string]$SteamRoot, [string]$Bridge,
                                [ValidateSet('Install','Uninstall','Rollback')][string]$Action) {
    Assert-CouchClosed
    $hashes = Get-CouchHashes
    $found = Find-CouchGame $SteamRoot
    $game = $found.Path
    $file = Join-Path $game 'version.dll'
    $package = Join-Path $Root 'native\build\version.dll'
    # One verified rollback target per extraction. Different development
    # releases can share a version string, so identify them only by digest.
    $builds = @(
        @{ Digest=$hashes.Previous; Label='1.2.0'; File='Forager-Couch-1.2.0.rollback' }
        @{ Digest=$hashes.PartyAlpha9; Label='2.0.0-alpha.9-dev'; File='Forager-Couch-2.0.0-alpha.9-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha8; Label='2.0.0-alpha.8-dev'; File='Forager-Couch-2.0.0-alpha.8-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha7; Label='2.0.0-alpha.7-dev'; File='Forager-Couch-2.0.0-alpha.7-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha6; Label='2.0.0-alpha.6-dev'; File='Forager-Couch-2.0.0-alpha.6-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha5; Label='2.0.0-alpha.5-dev'; File='Forager-Couch-2.0.0-alpha.5-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha4; Label='2.0.0-alpha.4-dev'; File='Forager-Couch-2.0.0-alpha.4-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha3; Label='2.0.0-alpha.3-dev'; File='Forager-Couch-2.0.0-alpha.3-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha2; Label='2.0.0-alpha.2-dev'; File='Forager-Couch-2.0.0-alpha.2-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha1; Label='2.0.0-alpha.1-dev'; File='Forager-Couch-2.0.0-alpha.1-dev.rollback' }
        @{ Digest=$hashes.Sigils; Label='1.3.6-dev'; File='Forager-Couch-1.3.6-dev.rollback' }
        @{ Digest=$hashes.Continuity; Label='1.3.5-dev'; File='Forager-Couch-1.3.5-dev.rollback' }
        @{ Digest=$hashes.Review; Label='1.3.4-dev'; File='Forager-Couch-1.3.4-dev.rollback' }
        @{ Digest=$hashes.Audit; Label='1.3.3-dev'; File='Forager-Couch-1.3.3-dev.rollback' }
        @{ Digest=$hashes.Parity; Label='1.3.2-dev'; File='Forager-Couch-1.3.2-dev.rollback' }
        @{ Digest=$hashes.Session; Label='1.3.1-dev'; File='Forager-Couch-1.3.1-dev.rollback' }
        @{ Digest=$hashes.Polish; Label='1.3.0-dev polish'; File='Forager-Couch-1.3.0-dev-polish.rollback' }
        @{ Digest=$hashes.Recipes; Label='1.3.0-dev recipes'; File='Forager-Couch-1.3.0-dev-recipes.rollback' }
        @{ Digest=$hashes.Cues; Label='1.3.0-dev cues'; File='Forager-Couch-1.3.0-dev-cues.rollback' }
    )
    $receipt = Join-Path $Root 'installed.sha256'
    $old = Get-CouchExisting $file
    $removing = $Action -eq 'Uninstall'
    if($removing -and !$old -and !(Test-Path -LiteralPath $receipt)) {
        Write-Host 'Local co-op is already removed.'
        return
    }
    # Removal still works after a Steam update or a new Workshop subscription.
    if(!$removing) {
        if($found.Manifest -notmatch '"buildid"\s+"6160665"' -or
           (Get-CouchDigest (Join-Path $game 'Forager.exe')) -ne $hashes.Exe -or
           (Get-CouchDigest (Join-Path $game 'data.win')) -ne $hashes.Data) {
            throw 'This mod requires the original Steam Forager 4.1.9 build 6160665.'
        }
        if(Test-Path -LiteralPath $Bridge) { throw 'Possible Workshop bridge conflict. No files changed.' }
    }
    $release = Get-CouchRelease $package
    $recognised = @($release)
    foreach($build in $builds) {
        if($Action -eq 'Install' -and $release -eq $build.Digest) {
            throw "The packaged DLL is still $($build.Label). Extract Forager-Couch-2.0.0-alpha.10-dev.zip into a fresh folder."
        }
        $recognised += $build.Digest
    }
    # A receipt is useful bookkeeping, never authority to replace another mod.
    if($old -and $old -notin $recognised) {
        throw "Unrecognised version.dll at $file. Left untouched. Use its original uninstaller first."
    }
    $receiptBefore = Get-CouchExisting $receipt
    if($receiptBefore -and ([IO.File]::ReadAllText($receipt)).Trim() -notin $recognised) {
        throw "Unknown installation receipt at $receipt. Extract this release to a fresh folder."
    }
    $source = $package
    $desired = $release
    if(!$removing) {
        $copies = @($builds | Where-Object { Test-Path -LiteralPath (Join-Path $Root $_.File) })
        if($copies.Count -gt 1) {
            throw 'Multiple rollback files in one folder. Use a fresh extraction for each upgrade.'
        }
    }
    if($removing) {
        $desired = ''
    } elseif($Action -eq 'Rollback') {
        if(!$copies.Count) { throw 'No backup found. Run Rollback.cmd from the folder used to upgrade.' }
        $previous = $copies[0]
        $desired = $previous.Digest
        $source = Join-Path $Root $previous.File
        if((Get-CouchExisting $source) -ne $desired) {
            throw "A verified $($previous.Label) backup was not found. Run Rollback.cmd from the folder used to upgrade."
        }
        if($old -and $old -notin @($release,$desired)) {
            throw 'A different build is installed. Use the rollback folder from its own upgrade.'
        }
    } elseif($old -and $old -ne $desired) {
        $previous = @($builds | Where-Object { $_.Digest -eq $old })[0]
        if($copies.Count -and $copies[0].Digest -ne $old) {
            throw 'A different rollback file is already present. Extract this release to a fresh folder.'
        }
        $backup = Join-Path $Root $previous.File
        if(!(Test-Path -LiteralPath $backup)) {
            $copy = New-CouchTemporaryName $backup
            try {
                [IO.File]::Copy($file,$copy,$false)
                if((Get-CouchDigest $copy) -ne $old) { throw 'Could not verify the old mod backup.' }
                [IO.File]::Move($copy,$backup)
            } finally { Clear-CouchTemporary $copy $old }
        }
        if((Get-CouchDigest $backup) -ne $old) { throw "Unexpected backup at $backup. Left untouched." }
    }

    $payload = New-CouchTemporaryName $file
    $record = New-CouchTemporaryName $receipt
    $receiptAfter = ''
    try {
        if($desired) {
            if($desired -ne $old) {
                [IO.File]::Copy($source,$payload,$false)
                if((Get-CouchDigest $payload) -ne $desired) { throw 'Staged copy failed verification.' }
            }
            $stream = [IO.File]::Open($record,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write)
            try {
                $ascii = [Text.Encoding]::ASCII.GetBytes($desired + [Environment]::NewLine)
                $stream.Write($ascii,0,$ascii.Length)
            } finally { $stream.Dispose() }
            $receiptAfter = Get-CouchDigest $record
            if(([IO.File]::ReadAllText($record)).Trim() -ne $desired) { throw 'Could not verify the receipt.' }
        }
        Assert-CouchClosed
        Publish-CouchFile $file $old $payload $desired {
            Publish-CouchFile $receipt $receiptBefore $record $receiptAfter
        }
    } finally {
        Clear-CouchTemporary $payload $desired
        Clear-CouchTemporary $record $receiptAfter
    }
    if($removing) { Write-Host 'Local co-op removed. Saves and backups preserved.' }
    elseif($Action -eq 'Rollback') { Write-Host "Forager Couch $($previous.Label) restored. Start Forager in Steam." }
    elseif($old -eq $desired) { Write-Host 'This release is already installed.' }
    else {
        Write-Host "Installed Forager Couch 2.0.0-alpha.10-dev in $game."
        Write-Host 'Launch Forager in Steam and choose Controller. Press Start on pad 2 once P1 can walk in a Classic world.'
        if($old) { Write-Host "To return to $($previous.Label), keep this folder and use Rollback.cmd." }
    }
}

# The offline fixture imports the functions only. Direct invocation always
# uses Steam discovery and checks the running game before any changes.
if($MyInvocation.InvocationName -eq '.') { return }
try {
    if($Uninstall -and $Rollback) { throw 'Choose either Uninstall or Rollback.' }
    $action = if($Rollback) { 'Rollback' } elseif($Uninstall) { 'Uninstall' } else { 'Install' }
    $steam = (Get-ItemProperty -LiteralPath 'HKCU:\Software\Valve\Steam' -Name SteamPath).SteamPath
    Invoke-CouchDeployment $PSScriptRoot $steam (Join-Path $env:LOCALAPPDATA 'Forager\catch_error.dll') $action
} catch {
    Write-Host $_.Exception.Message -ForegroundColor Red
    exit 1
}
