# Standalone deployment fixture. No registry, installed game or Steam access.
$ErrorActionPreference = 'Stop'
$worker = [Diagnostics.Process]::GetCurrentProcess()
$priority = $worker.PriorityClass
$worker.PriorityClass = 'Idle'
$here = (Resolve-Path -LiteralPath $PSScriptRoot).ProviderPath
$sandbox = Join-Path $here ('fixture-' + [Guid]::NewGuid().ToString('N').Substring(0,12))
$made = $false

function Write-Fixture([string]$Path,[string]$Value) {
    [IO.File]::WriteAllText($Path,$Value,[Text.Encoding]::ASCII)
}
function Assert-Fixture([bool]$Condition,[string]$Message) {
    if(!$Condition) { throw "Fixture failed - $Message" }
}
function Invoke-Fixture([string]$Action='Install') {
    $script:checks = 0
    Invoke-CouchDeployment $mod $libraries $bridge $Action 6>$null
}
function Assert-Refused([string]$Action,[string]$Pattern) {
    $why = ''
    try { Invoke-Fixture $Action } catch { $why = $_.Exception.Message }
    if(!$why -or $why -notmatch $Pattern) { throw "Expected $Action refusal matching '$Pattern', received '$why'." }
}
function Assert-Installed([string]$Expected) {
    Assert-Fixture ((Get-CouchExisting $installed) -eq $Expected) 'unexpected installed bytes'
    if($Expected) {
        Assert-Fixture (([IO.File]::ReadAllText($marker)).Trim() -eq $Expected) 'receipt differs from installed bytes'
    } else {
        Assert-Fixture (!(Test-Path -LiteralPath $marker)) 'stale receipt'
    }
}
try {
    . (Join-Path $here '..\..\..\Deploy.ps1')
    # Pin the previous development digest before substituting the fixtures.
    $known = Get-CouchHashes
    Assert-Fixture ($known.PartyAlpha20 -eq 'A15BFC8CFBE5F54132A32519861FD0131C8C12E6CE428A47E09B7691580F89A0') 'wrong alpha 20 upgrade digest'
    Assert-Fixture ($known.PartyAlpha19 -eq '81A9A48A8A779A6C172E45EBCBCDF868B99B26683A2EFFCD1E8E2C082431708F') 'wrong alpha 19 upgrade digest'
    Assert-Fixture ($known.Phones20 -eq '9E95AC6A7736E68AE90909B9F9BBF48BC28A23DD67F773DF3CED4DBB2DCB027D') 'wrong alpha 20 phone digest'
    Assert-Fixture ($known.Phones19 -eq 'ABCD3A3C3F5DD17285BFE64290A427FA54F2BF5DEB1475797347D26343E53537') 'wrong alpha 19 phone digest'
    Assert-Fixture ($known.PartyAlpha18 -eq 'FD74170EA6DAB66089710D4C52F3943B0ABBB5748E38556A9DCD0921E500D059') 'wrong alpha 18 upgrade digest'
    Assert-Fixture ($known.PartyAlpha17 -eq 'C9B17E93251058898ACDED187E38868320E28EFF34C9970AA4CD8FD4632331FC') 'wrong alpha 17 upgrade digest'
    Assert-Fixture ($known.Phones18 -eq 'C4B4C81AC8DC72B4EC93333954BE9A4A1FBB6463BC734FBDD879435D24B60676') 'wrong alpha 18 phone digest'
    Assert-Fixture ($known.Phones17 -eq '18754F323CDECAAD0F9AB7352B479B273CE5E677E921AE667558CBF1A9B68D52') 'wrong alpha 17 phone digest'
    Assert-Fixture ($known.PartyAlpha16 -eq 'D85D13AE9946D6A06070CDF3E522140A4032F15CA722BE4D5CDB7533E0DAA17A') 'wrong alpha 16 upgrade digest'
    Assert-Fixture ($known.Phones16 -eq '53C682C41FEF03F84D5F41C41EF0456936DC1727306707998D86C32104A07035') 'wrong alpha 16 phone digest'
    Assert-Fixture ($known.PartyAlpha15 -eq 'AA8F72BEF8207BB4DD9537346BFA5073DF705A41A6404BE5DD51CD54FCD7F9BE') 'wrong alpha 15 upgrade digest'
    Assert-Fixture ($known.Phones15 -eq 'BCF21F1B615D77AE6C1278B15D8E36DAF6211018F9640E412624A888D583D3AA') 'wrong alpha 15 phone digest'
    Assert-Fixture ($known.PartyAlpha14 -eq 'C5902482E293F9667D40786938F1CD73E558025C98A67FEBE1F17E7AE3EEDE62') 'wrong alpha 14 upgrade digest'
    Assert-Fixture ($known.Phones14 -eq 'A8EFDC4DC1E11804B7478C50198F6693DB2A0F75831EDF365EA247135740CE54') 'wrong alpha 14 phone digest'
    Assert-Fixture ($known.PartyAlpha13 -eq 'DD6B5E2F4023197EF19869973CDCAE5B8DB015E61C1D49F3B7E78642FB2989A6') 'wrong alpha 13 upgrade digest'
    Assert-Fixture ($known.Phones13 -eq '77C47C2D6D67F388AAEEB45FD24259531D048409054BE890B8ADA75B15E9AA4A') 'wrong alpha 13 phone digest'
    Assert-Fixture ($known.PartyAlpha12 -eq 'BF546C0F5B08A83209A9365A8CFC69780CA2ABED35124A89A559266C03AE444A') 'wrong alpha 12 upgrade digest'
    Assert-Fixture ($known.PartyAlpha11 -eq '975D27C12CB5957D26B51799D323A5D38E55B9FD84A1CF786384D70E333C4BC2') 'wrong alpha 11 upgrade digest'
    Assert-Fixture ($known.PartyAlpha10 -eq '74AC72B0B88AB164063E1D8E0D7089E3BB5E27C1BC202AD18D2B8783BF565917') 'wrong alpha 10 upgrade digest'
    Assert-Fixture ($known.PartyAlpha9 -eq '472661B1B1E2CA01D385E5BB8C7973A27F7774FB47A357B12EFF4A77EF530866') 'wrong 2.0.0-alpha.9-dev upgrade digest'
    Assert-Fixture ($known.PartyAlpha8 -eq '91AF003F64FE2BC98F26B1F192BE6465342EEE6632E0F49398539B19A3D572F9') 'wrong 2.0.0-alpha.8-dev upgrade digest'
    Assert-Fixture ($known.PartyAlpha7 -eq 'AA71CA6D268ABA5B7BA953873E5E44470EC0CE0DE2E32BD1AD12B48A4D7F06DB') 'wrong 2.0.0-alpha.7-dev upgrade digest'
    Assert-Fixture ($known.PartyAlpha6 -eq 'F2229EA622192F1045F148E7F0FA4CAD2C473EC566DA3476CAAD160447A022A5') 'wrong 2.0.0-alpha.6-dev upgrade digest'
    Assert-Fixture ($known.PartyAlpha5 -eq '86B1F8F0080DDD86CDE53B65DEC9E46A53255FB09169DF7DEF9F17EF9ACDAAD6') 'wrong 2.0.0-alpha.5-dev upgrade digest'
    Assert-Fixture ($known.PartyAlpha4 -eq 'A080C6A6BE19AE5207793B74C090E37BD10571E800B25F12B0760566D7910048') 'wrong 2.0.0-alpha.4-dev upgrade digest'
    Assert-Fixture ($known.PartyAlpha3 -eq '8BBDAE57CDD4121A6E9D96B08BE9A1790FFDBBC51DAB2CEE00CD3479918620E3') 'wrong 2.0.0-alpha.3-dev upgrade digest'
    Assert-Fixture ($known.PartyAlpha2 -eq 'FD8ED2114D3BB4BC927B3F2C03AE7DFEECCA432739E13C0F3BD468759AA3C2D8') 'wrong 2.0.0-alpha.2-dev upgrade digest'
    Assert-Fixture ($known.PartyAlpha1 -eq 'B9761B29CF47B3C5ED70484AE5285A7BCC2FC29DF79FFCBB3C792C1C2A78724A') 'wrong 2.0.0-alpha.1-dev upgrade digest'
    Assert-Fixture ($known.Sigils -eq '9F86650D0E8C15099E9BD1F7183686F9249451E7DD1E20DB5DEB8497C2255852') 'wrong 1.3.6-dev upgrade digest'
    Assert-Fixture ($known.Continuity -eq '86B5797A004C4BEC27B1A7C21E9AF6C32EA7254FEFFF42FD24D203634050F97F') 'wrong 1.3.5-dev upgrade digest'
    # Replace machine-specific checks before calling the functions under test.
    function Get-CouchHashes { return $script:fixtureHashes }
    function Assert-CouchClosed {
        ++$script:checks
        if($script:checks -eq $script:pretendRunningAt) { throw 'Close Forager and try again.' }
        if($script:checks -eq 2 -and $script:modifyReceipt) { Write-Fixture $marker 'external change' }
        if($script:checks -eq 2 -and $script:modifyDll) { Write-Fixture $installed 'external DLL' }
    }
    $script:pretendRunningAt = 0
    $script:modifyReceipt = $script:modifyDll = $false
    if(Test-Path -LiteralPath $sandbox) { throw 'Fixture folder already exists.' }
    $null = [IO.Directory]::CreateDirectory($sandbox)
    $made = $true
    $libraries = Join-Path $sandbox 's'
    $other = Join-Path $sandbox ('lib [b]' + [char]0x0141 + [char]0x6771)
    $mod = Join-Path $sandbox 'mod [3]'
    $game = Join-Path $other 'steamapps\common\Forager'
    $null = [IO.Directory]::CreateDirectory((Join-Path $libraries 'steamapps'))
    $null = [IO.Directory]::CreateDirectory((Join-Path $mod 'native\build'))
    $null = [IO.Directory]::CreateDirectory($game)
    $bridge = Join-Path $sandbox 'catch_error.dll'
    $marker = Join-Path $mod 'installed.sha256'
    $backup = Join-Path $mod 'Forager-Couch-1.2.0.rollback'
    $installed = Join-Path $game 'version.dll'
    $manifest = Join-Path $other 'steamapps\appmanifest_751780.acf'
    $acf = '"appid" "751780" "installdir" "Forager" "buildid" "6160665"'
    $exe = Join-Path $game 'Forager.exe'
    $data = Join-Path $game 'data.win'
    $dll = Join-Path $mod 'native\build\version.dll'
    $production = 'fixture couch hooks %s GetFileVersionInfoByHandle'
    $prior = 'fixture old couch hooks %s GetFileVersionInfoByHandle'
    $libraryFile = Join-Path $libraries 'steamapps\libraryfolders.vdf'
    $offline = Join-Path $sandbox 'unavailable'
    $paths = foreach($entry in $offline,$other,$other) { '"path" "' + $entry.Replace('\','\\') + '"' }
    [IO.File]::WriteAllLines($libraryFile,[string[]]$paths,[Text.UTF8Encoding]::new($false))
    Write-Fixture $manifest $acf
    Write-Fixture $exe 'fixture executable'
    Write-Fixture $data 'fixture data'
    Write-Fixture $installed $prior
    $script:fixtureHashes = @{ Previous = Get-CouchDigest $installed; Exe = Get-CouchDigest $exe; Data = Get-CouchDigest $data }
    $legacy = $script:fixtureHashes.Previous
    $phoneRoot=Join-Path $mod 'companion'
    $phoneList=foreach($name in (Get-PhoneComponents)) {
        $path = Join-Path $phoneRoot $name
        [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($path))
        Write-Fixture $path ('sample '+$name)
        $hash = Get-CouchDigest $path
        if($name -eq 'runtime/node.exe'){$script:fixtureHashes.Runtime=$hash}
        "$hash  $name"
    }
    [IO.File]::WriteAllLines((Join-Path $phoneRoot 'phones.sha256'),[string[]]$phoneList)
    $phones=Join-Path $game 'ForagerCouch.Phones'
    $devBuilds = [ordered]@{
        partyAlpha20 = '2.0.0-alpha.20-dev'
        partyAlpha19 = '2.0.0-alpha.19-dev'
        partyAlpha18 = '2.0.0-alpha.18-dev'
        partyAlpha17 = '2.0.0-alpha.17-dev'
        partyAlpha16 = '2.0.0-alpha.16-dev'
        partyAlpha15 = '2.0.0-alpha.15-dev'
        partyAlpha14 = '2.0.0-alpha.14-dev'
        partyAlpha13 = '2.0.0-alpha.13-dev'
        partyAlpha12 = '2.0.0-alpha.12-dev'
        partyAlpha11 = '2.0.0-alpha.11-dev'
        partyAlpha10 = '2.0.0-alpha.10-dev'
        phone03 = '2.0.0-phone.03'
        phone04 = '2.0.0-phone.04'
        partyAlpha9 = '2.0.0-alpha.9-dev'
        partyAlpha8 = '2.0.0-alpha.8-dev'
        partyAlpha7 = '2.0.0-alpha.7-dev'
        partyAlpha6 = '2.0.0-alpha.6-dev'
        partyAlpha5 = '2.0.0-alpha.5-dev'
        partyAlpha4 = '2.0.0-alpha.4-dev'
        partyAlpha3 = '2.0.0-alpha.3-dev'
        partyAlpha2 = '2.0.0-alpha.2-dev'
        partyAlpha1 = '2.0.0-alpha.1-dev'
        sigils = '1.3.6-dev'
        continuity = '1.3.5-dev'
        review = '1.3.4-dev'
        audit = '1.3.3-dev'
        parity = '1.3.2-dev'
        session = '1.3.1-dev'
        polish = '1.3.0-dev-polish'
        recipes = '1.3.0-dev-recipes'
        cues = '1.3.0-dev-cues'
    }
    $priorText = @{}
    foreach($version in $devBuilds.Keys) {
        $priorText[$version] = "fixture $version couch hooks %s GetFileVersionInfoByHandle"
        Write-Fixture $dll $priorText[$version]
        $script:fixtureHashes[$version] = Get-CouchDigest $dll
    }
    Write-Fixture $dll $production
    $normal = Get-CouchDigest $dll
    Write-Fixture "$dll.sha256" $normal

    $incomplete = $phoneList | Where-Object { $_ -notlike '*server/actions.mjs' }
    [IO.File]::WriteAllLines((Join-Path $phoneRoot 'phones.sha256'),[string[]]$incomplete)
    Assert-Refused Install 'Missing phone component'
    Assert-Fixture ((Get-CouchDigest $installed) -eq $legacy) 'truncated host list affected the game'
    [IO.File]::WriteAllLines((Join-Path $phoneRoot 'phones.sha256'),[string[]]$phoneList)
    $hostScript = Join-Path $phoneRoot 'server\start.mjs'
    Write-Fixture $hostScript 'changed'
    Assert-Refused Install 'Missing or changed phone component'
    Write-Fixture $hostScript 'sample server/start.mjs'
    Assert-Fixture (!(Test-Path -LiteralPath $backup)) 'phone checks staged a backup'
    Write-Output 'PASS incomplete phone host refused before changing the game'
    $discovered = Find-CouchGame $libraries
    Assert-Fixture ($discovered.Path -eq $game) 'UTF-8 library name or duplicate library path'
    $duplicateGame = Join-Path $libraries 'steamapps\common\Forager'
    $duplicateManifest = Join-Path $libraries 'steamapps\appmanifest_751780.acf'
    $null = [IO.Directory]::CreateDirectory($duplicateGame)
    Write-Fixture $duplicateManifest $acf
    Write-Fixture (Join-Path $duplicateGame 'Forager.exe') 'fixture second executable'
    foreach($verb in 'Install','Rollback','Uninstall') {
        Assert-Refused $verb 'More than one Steam Forager'
    }
    Assert-Fixture ((Get-CouchDigest $installed) -eq $legacy) 'ambiguous discovery touched the DLL'
    Assert-Fixture (!(Test-Path -LiteralPath $backup)) 'ambiguous discovery staged a backup'
    Remove-Item -LiteralPath $duplicateManifest
    Write-Output 'PASS UTF-8 library, missing and repeated paths, ambiguous installations block every operation'

    Remove-Item -LiteralPath $dll
    Assert-Refused Install 'Compiled mod missing'
    Write-Fixture $dll $production
    Remove-Item -LiteralPath "$dll.sha256"
    Assert-Refused Install 'checksum missing'
    Write-Fixture $dll $prior
    Write-Fixture "$dll.sha256" $legacy
    Assert-Refused Install 'packaged DLL is still 1.2.0'
    Assert-Fixture ((Get-CouchDigest $installed) -eq $legacy) 'incomplete package changed installed DLL'
    Assert-Fixture (!(Test-Path -LiteralPath $marker)) 'invalid package produced a receipt'
    Write-Fixture $dll $production
    Write-Fixture "$dll.sha256" $normal
    Write-Output 'PASS missing binary or checksum and previous release in the new package rejected'

    # Distinct rollback files also cover builds that share a version.
    foreach($version in $devBuilds.Keys) {
        $text = $priorText[$version]
        $digest = $script:fixtureHashes[$version]
        $backupName = "Forager-Couch-$($devBuilds[$version]).rollback"
        $copy = Join-Path $mod $backupName
        Write-Fixture $installed $text
        Write-Fixture $dll $text
        Write-Fixture "$dll.sha256" $digest
        Assert-Refused Install 'packaged DLL is still'
        Write-Fixture $dll $production
        Write-Fixture "$dll.sha256" $normal
        Assert-Refused Rollback 'No backup found'
        $stable = $version -in 'partyAlpha13','partyAlpha14','partyAlpha15','partyAlpha16','partyAlpha17','partyAlpha18','partyAlpha19','partyAlpha20'
        $phoneVersion = $version -replace '^partyAlpha','Phones'
        if($stable) {
            # Alpha 13 and later share the same live directory.
            $oldCopy=Join-Path $mod 'ForagerCouch.Phones.rollback'
            $oldPackage=Join-Path $phones 'package.json'
            [void][IO.Directory]::CreateDirectory($phones)
            Write-Fixture $oldPackage 'old stable host'
            $script:fixtureHashes[$phoneVersion]=Get-PhoneInventoryDigest (Read-PhoneInventory $game $phones $null)
            Write-Fixture $oldPackage 'modified'
            Assert-Refused Install 'phone'
            Assert-Fixture ((Get-CouchDigest $installed) -eq $digest) 'changed previous host allowed DLL upgrade'
            Assert-Fixture (([IO.File]::ReadAllText($oldPackage)) -eq 'modified') 'changed previous host overwritten'
            Assert-Fixture (!(Test-Path -LiteralPath $oldCopy)) 'changed previous host moved to rollback'
            Write-Fixture $oldPackage 'old stable host'
        } elseif($version -eq 'partyAlpha12'){
            $oldFolder=Join-Path $game 'ForagerCouch.Phones.12'
            $oldCopy=Join-Path $mod 'ForagerCouch.Phones.12.rollback'
            [void][IO.Directory]::CreateDirectory($oldFolder)
            Write-Fixture (Join-Path $oldFolder 'package.json') 'old'
            $script:fixtureHashes.Phones12=Get-PhoneInventoryDigest (Read-PhoneInventory $game $oldFolder $null)
            Write-Fixture (Join-Path $oldFolder 'note.txt') 'keep'
            Move-PreviousPhones $mod $game $false 3>$null
            Assert-Fixture (Test-Path -LiteralPath (Join-Path $oldFolder 'note.txt')) 'modified legacy folder moved'
            Remove-Item -LiteralPath (Join-Path $oldFolder 'note.txt')
        }
        Invoke-Fixture
        Assert-Installed $normal
        if($stable) {
            Assert-Fixture ((Get-PhoneInventoryDigest (Read-PhoneInventory $mod $oldCopy $null)) -eq $script:fixtureHashes[$phoneVersion]) 'wrong stable phone backup'
            Assert-PhoneContents $game $phones (Get-PhoneFiles $mod)
        } elseif($version -eq 'partyAlpha12'){
            Assert-Fixture ((Test-Path -LiteralPath $oldCopy) -and !(Test-Path -LiteralPath $oldFolder)) 'old phone folder still in game'
        }
        Assert-Fixture ((Get-CouchDigest $copy) -eq $digest) 'wrong development backup'
        Assert-Fixture ((Get-CouchDigest (Join-Path $phones 'runtime\node.exe')) -eq $script:fixtureHashes.Runtime) 'missing built-in host'
        Invoke-Fixture
        Assert-Installed $normal
        Write-Fixture $copy $prior
        Assert-Refused Rollback 'verified .* backup'
        Assert-Installed $normal
        Write-Fixture $copy $text
        if($stable) {
            $archivedPackage=Join-Path $oldCopy 'package.json'
            Write-Fixture $archivedPackage 'modified'
            Assert-Refused Rollback 'phone'
            Assert-Installed $normal
            Assert-PhoneContents $game $phones (Get-PhoneFiles $mod)
            Assert-Fixture (([IO.File]::ReadAllText($archivedPackage)) -eq 'modified') 'changed phone backup overwritten'
            Write-Fixture $archivedPackage 'old stable host'
        } elseif($version -eq 'partyAlpha12') {
            Write-Fixture (Join-Path $oldCopy 'package.json') 'modified'
            Assert-Refused Rollback 'Unrecognised phone contents'
            Assert-Installed $normal
            Write-Fixture (Join-Path $oldCopy 'package.json') 'old'
        }
        Invoke-Fixture Rollback
        Assert-Installed $digest
        if($version -eq 'partyAlpha12'){
            Assert-Fixture ((Test-Path -LiteralPath $oldFolder) -and !(Test-Path -LiteralPath $oldCopy)) 'old host missing after rollback'
            Write-Output 'PASS single active phone folder, legacy backup, altered folder preservation and verified rollback'
        }
        if($stable) {
            Assert-Fixture (!(Test-Path -LiteralPath $oldCopy)) 'rollback did not consume the stable phone backup'
            Assert-Fixture ((Get-PhoneInventoryDigest (Read-PhoneInventory $game $phones $null)) -eq $script:fixtureHashes[$phoneVersion]) 'stable host was not restored'
        } else {
            Assert-Fixture (!(Test-Path -LiteralPath $phones)) 'rollback did not restore the old layout'
        }
        Invoke-Fixture Rollback
        Assert-Installed $digest
        if($stable) {
            Assert-Fixture (!(Test-Path -LiteralPath $oldCopy)) 'repeated rollback recreated the phone backup'
            Assert-Fixture ((Get-PhoneInventoryDigest (Read-PhoneInventory $game $phones $null)) -eq $script:fixtureHashes[$phoneVersion]) 'repeated rollback changed the stable host'
        }
        Invoke-Fixture
        Assert-Installed $normal
        if($stable) {
            Assert-PhoneContents $game $phones (Get-PhoneFiles $mod)
            Assert-Fixture ((Get-PhoneInventoryDigest (Read-PhoneInventory $mod $oldCopy $null)) -eq $script:fixtureHashes[$phoneVersion]) 'reinstall failed to archive the previous stable host'
        }
        Invoke-Fixture Uninstall
        Assert-Installed ''
        if($stable) {
            Assert-Fixture (!(Test-Path -LiteralPath $phones)) 'uninstall left the current host installed'
            Assert-Fixture ((Get-PhoneInventoryDigest (Read-PhoneInventory $mod $oldCopy $null)) -eq $script:fixtureHashes[$phoneVersion]) 'uninstall changed the stable host backup'
            Remove-Item -LiteralPath $archivedPackage
            [IO.Directory]::Delete($oldCopy,$false)
            Write-Output 'PASS stable phone folder upgrade, tamper checks, repeated rollback and reinstall'
        }
        Assert-Fixture ((Get-CouchDigest $copy) -eq $digest) 'development backup missing after removal'
        Remove-Item -LiteralPath $copy
        Write-Output "PASS $($devBuilds[$version]) upgrade, verified rollback, repeated operations and preserved backup"
    }
    Write-Fixture $installed $priorText.Recipes
    Write-Fixture $backup $prior
    Assert-Refused Install 'different rollback'
    Assert-Refused Rollback 'different build'
    Write-Fixture $copy $priorText.Cues
    Assert-Refused Install 'Multiple rollback'
    Assert-Refused Rollback 'Multiple rollback'
    Assert-Fixture ((Get-CouchDigest $installed) -eq $script:fixtureHashes.Recipes) 'mixed rollback folder changed DLL'
    Assert-Fixture ((Get-CouchDigest $backup) -eq $legacy) 'mixed rollback folder changed legacy copy'
    Assert-Fixture ((Get-CouchDigest $copy) -eq $script:fixtureHashes.Cues) 'mixed rollback folder changed dev copy'
    Remove-Item -LiteralPath $copy
    Remove-Item -LiteralPath $backup
    Write-Fixture $installed $prior
    Write-Output 'PASS wrong rollback folder and ambiguous backups preserve every build'

    Invoke-Fixture
    Assert-Installed $normal
    Assert-Fixture ((Get-CouchDigest $backup) -eq $legacy) 'verified backup absent'
    Write-Output 'PASS upgrade from known previous DLL with no receipt in a secondary library'
    Remove-Item -LiteralPath $marker
    Invoke-Fixture
    Assert-Installed $normal
    Invoke-Fixture Rollback
    Assert-Installed $legacy
    Invoke-Fixture Rollback
    Assert-Installed $legacy
    Invoke-Fixture
    Assert-Installed $normal
    Write-Output 'PASS idempotent install, repaired receipt, verified rollback and repeat upgrade'
    Write-Fixture $backup 'unknown backup'
    Assert-Refused Rollback 'verified 1.2.0 backup'
    Assert-Installed $normal
    Write-Fixture $installed $prior
    Assert-Refused Install 'unexpected backup'
    Assert-Fixture (([IO.File]::ReadAllText($backup)) -eq 'unknown backup') 'unknown backup overwritten'
    Assert-Fixture ((Get-CouchDigest $installed) -eq $legacy) 'previous version overwritten'
    Write-Fixture $backup $prior
    Write-Output 'PASS altered rollback file blocks upgrade and rollback without overwriting either file'
    Write-Fixture $installed 'foreign DLL'
    $foreign = Get-CouchDigest $installed
    Write-Fixture $marker $foreign
    foreach($verb in 'Install','Rollback','Uninstall') { Assert-Refused $verb 'Unrecognised version.dll' }
    Assert-Installed $foreign
    Write-Fixture $installed $prior
    Assert-Refused Install 'Unknown installation receipt'
    Assert-Fixture ((Get-CouchDigest $installed) -eq $legacy) 'unknown marker changed installed file'
    Write-Fixture $marker $legacy
    Write-Output 'PASS foreign DLL with matching receipt and stale unknown receipt both rejected'
    foreach($tag in 'COOP_DEBUG_PORT','ForagerCouchInput','LabProfiles','couch: growth study') {
        foreach($enc in [Text.Encoding]::ASCII,[Text.Encoding]::Unicode) {
            [IO.File]::WriteAllText($dll,$production+$tag,$enc)
            Write-Fixture "$dll.sha256" (Get-CouchDigest $dll)
            Assert-Refused Install 'Test DLL detected'
            Assert-Installed $legacy
        }
    }
    Write-Fixture $dll 'unrelated package'
    Write-Fixture "$dll.sha256" (Get-CouchDigest $dll)
    Assert-Refused Install 'does not contain'
    Write-Fixture $dll $production
    Assert-Refused Install 'checksum mismatch'
    Write-Fixture "$dll.sha256" $normal
    Assert-Installed $legacy
    Write-Output 'PASS lab markers in ASCII and UTF-16LE, unrelated package and mismatched checksum rejected'
    Write-Fixture $manifest ($acf.Replace('751780','123456'))
    Assert-Refused Install 'not found'
    Write-Fixture $manifest ($acf.Replace('6160665','0'))
    Assert-Refused Install '4.1.9'
    Write-Fixture $manifest $acf
    Write-Fixture $exe 'changed executable'
    Assert-Refused Install '4.1.9'
    Write-Fixture $exe 'fixture executable'
    Write-Fixture $data 'changed data'
    Assert-Refused Install '4.1.9'
    Write-Fixture $data 'fixture data'
    Write-Fixture $bridge 'dummy conflict'
    foreach($verb in 'Install','Rollback') { Assert-Refused $verb 'bridge conflict' }
    Remove-Item -LiteralPath $bridge
    Assert-Installed $legacy
    Write-Output 'PASS wrong app, build, executable, data and Workshop bridge rejected'
    foreach($n in 1,2) {
        $script:pretendRunningAt = $n
        Assert-Refused Install 'Close Forager'
        Assert-Installed $legacy
    }
    $script:pretendRunningAt = 0
    Write-Output 'PASS simulated running-game rejection before staging and before commit'
    $script:modifyReceipt = $true
    Assert-Refused Install 'File changed during deployment'
    Assert-Fixture ((Get-CouchDigest $installed) -eq $legacy) 'old DLL not restored after receipt error'
    Assert-Fixture (([IO.File]::ReadAllText($marker)) -eq 'external change') 'overwrote changed receipt'
    $script:modifyReceipt = $false
    Write-Fixture $marker $legacy
    $script:modifyDll = $true
    Assert-Refused Install 'File changed during deployment'
    Assert-Fixture (([IO.File]::ReadAllText($installed)) -eq 'external DLL') 'overwrote concurrent DLL'
    $script:modifyDll = $false
    Write-Fixture $installed $prior
    Assert-Installed $legacy
    Write-Output 'PASS receipt conflict restores previous DLL, concurrent external DLL left in place'
    Invoke-Fixture Uninstall
    Assert-Installed ''
    Invoke-Fixture
    Assert-Installed $normal
    Remove-Item -LiteralPath $marker
    Write-Fixture $manifest ($acf.Replace('6160665','8888888'))
    Write-Fixture $bridge 'dummy conflict'
    Invoke-Fixture Uninstall
    Invoke-Fixture Uninstall
    Assert-Installed ''
    Assert-Fixture ((Get-CouchDigest $backup) -eq $legacy) 'uninstall removed rollback copy'
    Assert-Fixture ((Get-CouchDigest $exe) -eq $script:fixtureHashes.Exe) 'executable changed'
    Assert-Fixture ((Get-CouchDigest $data) -eq $script:fixtureHashes.Data) 'data changed'
    Assert-Fixture (!(Get-ChildItem -LiteralPath $sandbox -Filter '*.tmp' -Recurse -Force)) 'temporary file left behind'
    Write-Output 'PASS clean install and removal with missing receipt, changed game build and preserved backup'
    Write-Fixture $marker 'foreign receipt'
    Assert-Refused Uninstall 'Unknown installation receipt'
    Assert-Fixture (([IO.File]::ReadAllText($marker)) -eq 'foreign receipt') 'unknown receipt removed'
    foreach($recognised in $normal,$legacy) {
        Write-Fixture $marker $recognised
        Invoke-Fixture Uninstall
        Assert-Installed ''
    }
    Assert-Fixture ((Get-CouchDigest $backup) -eq $legacy) 'orphan receipt removal touched backup'
    Assert-Fixture (!(Get-ChildItem -LiteralPath $sandbox -Filter '*.tmp' -Recurse -Force)) 'temporary receipt left behind'
    Write-Output 'PASS uninstall only clears recognised orphan receipts and leaves rollback copy intact'
} finally {
    try {
        if($made) {
            $resolved = (Resolve-Path -LiteralPath $sandbox).ProviderPath
            if($resolved -ne $sandbox -or [IO.Path]::GetDirectoryName($resolved) -ne $here -or
               [IO.Path]::GetFileName($resolved) -notmatch '^fixture-[0-9a-f]{12}$' -or
               ((Get-Item -LiteralPath $resolved -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
                throw 'Unexpected fixture path. Cleanup skipped.'
            }
            Remove-Item -LiteralPath $resolved -Recurse -Force
        }
    } finally { $worker.PriorityClass = $priority }
}
