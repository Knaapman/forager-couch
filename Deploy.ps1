param([switch]$Uninstall, [switch]$Rollback)
$ErrorActionPreference = 'Stop'

function Get-CouchHashes {
    @{
        Previous = '083DE21617764FEC2B8FAB2198AAFD804E6781482D325863B5A3124A11BF41A5'
        Runtime = '028B5B7034737B404997F65A9F594100D8CD39E0F138E0AAA56F2C991D16909D'
        Phones11 = '697BEB3B3B77515C0BEE228104B2420B1F219DBC5A7E6FE26AABCE7B4E106B84'
        Phones12 = '2DB75B2FE2CD3E649E1CD7CA717ABE7ADFDD74B1127E54445AC04DA538958F25'
        Phones14 = 'A8EFDC4DC1E11804B7478C50198F6693DB2A0F75831EDF365EA247135740CE54'
        PartyAlpha20 = 'A15BFC8CFBE5F54132A32519861FD0131C8C12E6CE428A47E09B7691580F89A0'
        PartyAlpha19 = '81A9A48A8A779A6C172E45EBCBCDF868B99B26683A2EFFCD1E8E2C082431708F'
        PartyAlpha18 = 'FD74170EA6DAB66089710D4C52F3943B0ABBB5748E38556A9DCD0921E500D059'
        PartyAlpha17 = 'C9B17E93251058898ACDED187E38868320E28EFF34C9970AA4CD8FD4632331FC'
        Phones20 = '9E95AC6A7736E68AE90909B9F9BBF48BC28A23DD67F773DF3CED4DBB2DCB027D'
        Phones19 = 'ABCD3A3C3F5DD17285BFE64290A427FA54F2BF5DEB1475797347D26343E53537'
        Phones18 = 'C4B4C81AC8DC72B4EC93333954BE9A4A1FBB6463BC734FBDD879435D24B60676'
        Phones17 = '18754F323CDECAAD0F9AB7352B479B273CE5E677E921AE667558CBF1A9B68D52'
        PartyAlpha16 = 'D85D13AE9946D6A06070CDF3E522140A4032F15CA722BE4D5CDB7533E0DAA17A'
        Phones16 = '53C682C41FEF03F84D5F41C41EF0456936DC1727306707998D86C32104A07035'
        PartyAlpha15 = 'AA8F72BEF8207BB4DD9537346BFA5073DF705A41A6404BE5DD51CD54FCD7F9BE'
        Phones15 = 'BCF21F1B615D77AE6C1278B15D8E36DAF6211018F9640E412624A888D583D3AA'
        PartyAlpha14 = 'C5902482E293F9667D40786938F1CD73E558025C98A67FEBE1F17E7AE3EEDE62'
        Phones13 = '77C47C2D6D67F388AAEEB45FD24259531D048409054BE890B8ADA75B15E9AA4A'
        PartyAlpha13 = 'DD6B5E2F4023197EF19869973CDCAE5B8DB015E61C1D49F3B7E78642FB2989A6'
        PartyAlpha12 = 'BF546C0F5B08A83209A9365A8CFC69780CA2ABED35124A89A559266C03AE444A'
        PartyAlpha11 = '975D27C12CB5957D26B51799D323A5D38E55B9FD84A1CF786384D70E333C4BC2'
        PartyAlpha10 = '74AC72B0B88AB164063E1D8E0D7089E3BB5E27C1BC202AD18D2B8783BF565917'
        Phone03 = '353A477F6A2BC1A1431496AFBC0FACE5043D72E0347070EEDBEF8BDD47C7A103'
        Phone04 = 'F5D053B79BFA5EC95158F7D736AF6494CD7D0158D794EFA79D21A635FF6F33BC'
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
# Phone files use one shared directory beside version.dll. Never merge
# unfamiliar files, follow links, or recursively erase a game directory.
function Get-PhoneComponents {
    @(
        'dist/CouchCompanion.apk', 'package.json', 'public/app.js',
        'public/art/amulet.svg', 'public/art/anvil.svg', 'public/art/backpack.svg',
        'public/art/bank.svg', 'public/art/beet.svg', 'public/art/berry.svg',
        'public/art/bolt.svg', 'public/art/bone.svg', 'public/art/boots.svg',
        'public/art/bottle.svg', 'public/art/bow.svg', 'public/art/bread.svg',
        'public/art/brick.svg', 'public/art/bridge.svg', 'public/art/coal.svg',
        'public/art/coin.svg', 'public/art/crystal.svg', 'public/art/egg.svg',
        'public/art/emerald.svg', 'public/art/fiber.svg', 'public/art/fish.svg',
        'public/art/flower.svg', 'public/art/forge.svg', 'public/art/furnace.svg',
        'public/art/glass.svg', 'public/art/glove.svg', 'public/art/gold.svg',
        'public/art/goldOre.svg', 'public/art/heart.svg', 'public/art/hide.svg',
        'public/art/iron.svg', 'public/art/ironOre.svg', 'public/art/island.svg',
        'public/art/jelly.svg', 'public/art/key.svg', 'public/art/landscape.svg',
        'public/art/leather.svg', 'public/art/market.svg', 'public/art/meat.svg',
        'public/art/mill.svg', 'public/art/orange.svg', 'public/art/p1.svg',
        'public/art/p2.svg', 'public/art/p3.svg', 'public/art/p4.svg',
        'public/art/pickaxe.svg', 'public/art/potion.svg', 'public/art/ruby.svg',
        'public/art/sand.svg', 'public/art/shield.svg', 'public/art/shovel.svg',
        'public/art/steel.svg', 'public/art/stone.svg', 'public/art/sword.svg',
        'public/art/table.svg', 'public/art/thread.svg', 'public/art/torch.svg',
        'public/art/vault.svg', 'public/art/wheat.svg', 'public/art/wood.svg',
        'public/demo.js', 'public/fonts/Jersey-OFL.txt', 'public/fonts/OFL.txt',
        'public/fonts/jersey.woff2', 'public/fonts/nunito.woff2', 'public/index.html',
        'public/style.css', 'runtime/LICENSE', 'runtime/node.exe',
        'server/actions.mjs', 'server/host.css', 'server/host.html',
        'server/host.js', 'server/live.mjs', 'server/pair-qr.mjs',
        'server/panels.mjs', 'server/server.mjs', 'server/start.mjs'
    )
}
function Get-PhoneFiles([string]$Root) {
    $list = @{}
    foreach($line in [IO.File]::ReadAllLines((Join-Path $Root 'companion\phones.sha256'))) {
        if($line -cnotmatch '^([0-9A-F]{64})  (runtime/(?:node\.exe|LICENSE)|package\.json|dist/CouchCompanion\.apk|(?:public/(?:art/|fonts/)?|server/)[a-zA-Z0-9_-]+\.(?:mjs|js|html|css|svg|txt|woff2))$') {
            throw 'Invalid phone file list.'
        }
        $list.Add($Matches[2].Replace('/','\'),$Matches[1])
    }
    $expected=Get-PhoneComponents
    foreach($name in $expected) {
        $required=$name.Replace('/','\')
        if(!$list.ContainsKey($required)){throw "Missing phone component $required"}
    }
    if($list.Count -ne $expected.Count){throw 'Unexpected phone component.'}
    if($list['runtime\node.exe'] -ne (Get-CouchHashes).Runtime){throw 'Unknown portable phone runtime.'}
    return $list
}
function Assert-PhonePath([string]$Base,[string]$Path) {
    $directory = (Resolve-Path -LiteralPath $Path).ProviderPath
    $parent = (Resolve-Path -LiteralPath $Base).ProviderPath
    $item = Get-Item -LiteralPath $directory -Force
    if(!$item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
       $directory -ne $Path -or [IO.Path]::GetDirectoryName($directory) -ne $parent) {
        throw "Unexpected phone directory $Path"
    }
}
function Read-PhoneInventory([string]$Game,[string]$Dir,[hashtable]$Expected) {
    Assert-PhonePath $Game $Dir
    $folders = @($Dir)
    $found = @{}
    for($i=0;$i -lt $folders.Count;$i++){
        foreach($item in Get-ChildItem -LiteralPath $folders[$i] -Force) {
            $rel = $item.FullName.Substring($Dir.Length+1)
            if($item.Attributes -band [IO.FileAttributes]::ReparsePoint){throw "Link in phone folder $rel"}
            if($item.PSIsContainer) {
                if($rel -notin 'runtime','dist','server','public','public\art','public\fonts'){throw "Unexpected folder $rel"}
                $folders += $item.FullName
            } else {
                if($Expected -and !$Expected.ContainsKey($rel)){throw "Unknown or changed phone file $rel"}
                if(!$Expected -and ($found.Count -ge 82 -or $item.Length -gt 128MB)){throw 'Unknown old phone folder.'}
                $found.Add($rel,(Get-CouchDigest $item.FullName))
            }
        }
    }
    return $found
}
function Assert-PhoneContents([string]$Game,[string]$Dir,[hashtable]$Files) {
    $found=Read-PhoneInventory $Game $Dir $Files
    if($found.Count -ne $Files.Count){throw 'Incomplete phone installation.'}
    foreach($name in $Files.Keys) {
        if($Files[$name] -ne $found[$name]){throw "Unknown or changed phone file $name"}
    }
}
# Match tools/phone_files.py's sorted, LF-terminated inventory. The
# earlier installs have no receipt inside the game directory.
function Get-PhoneInventoryDigest([hashtable]$Files) {
    [string[]]$paths=@($Files.Keys | ForEach-Object {$_.Replace('\','/')})
    [array]::Sort($paths,[StringComparer]::Ordinal)
    $lines=foreach($name in $paths) { $Files[$name.Replace('/','\')] + '  ' + $name + "`n" }
    $sha=[Security.Cryptography.SHA256]::Create()
    try { [BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes(($lines -join '')))).Replace('-','') }
    finally { $sha.Dispose() }
}
function Move-PreviousPhones([string]$Root,[string]$Game,[bool]$Restore) {
    $known=Get-CouchHashes
    foreach($number in 11,12) {
        $name="ForagerCouch.Phones.$number"
        $from=Join-Path $Game $name
        $to=Join-Path $Root "$name.rollback"
        $base=$Game
        $target=$Root
        if($Restore){$from,$to=$to,$from; $base,$target=$target,$base}
        if(!(Test-Path -LiteralPath $from)){continue}
        try {
            # Keep moves atomic. Never merge folders or replace an existing backup.
            if(Test-Path -LiteralPath $to){throw "Destination already exists at $to"}
            if([IO.Path]::GetPathRoot($base) -ne [IO.Path]::GetPathRoot($target)){throw 'Backup is on a different volume.'}
            $files=Read-PhoneInventory $base $from $null
            if((Get-PhoneInventoryDigest $files) -ne $known["Phones$number"]){throw 'Unrecognised phone contents.'}
            Assert-CouchClosed
            Move-CouchPhoneFolder $base $from $to $files $target
        } catch {
            if($Restore){throw}
            Write-Warning "Keeping $from in place. $_"
        }
    }
}
function Clear-PhoneStage([string]$Game,[string]$Dir,[hashtable]$Files) {
    if(!$Dir -or ![IO.Directory]::Exists($Dir)){return}
    Assert-PhonePath $Game $Dir
    if([IO.Path]::GetFileName($Dir) -notmatch '^\.couch-phones-[0-9a-f]{32}$'){throw 'Invalid phone stage.'}
    $subdirs = 'runtime','dist','server','public','public\art','public\fonts'
    foreach($sub in $subdirs) {
        $path = Join-Path $Dir $sub
        if([IO.Directory]::Exists($path)){Assert-PhonePath ([IO.Path]::GetDirectoryName($path)) $path}
    }
    foreach($rel in $Files.Keys) {
        $path = Join-Path $Dir $rel
        if([IO.File]::Exists($path) -and (Get-CouchDigest $path) -eq $Files[$rel]){[IO.File]::Delete($path)}
    }
    foreach($sub in 'public\art','public\fonts','runtime','dist','server','public','') {
        $path = if($sub){Join-Path $Dir $sub}else{$Dir}
        if([IO.Directory]::Exists($path) -and ![IO.Directory]::GetFileSystemEntries($path).Length){
            [IO.Directory]::Delete($path,$false)
        }
    }
}
function Move-CouchPhoneFolder([string]$Game,[string]$From,[string]$To,[hashtable]$Files,[string]$TargetBase=$Game) {
    # Windows can briefly hold a handle on a newly verified directory.
    # Retry only that rename, re-checking its identity after every wait.
    if([IO.Path]::GetDirectoryName([IO.Path]::GetFullPath($To)) -ne [IO.Path]::GetFullPath($TargetBase)) {
        throw 'Unexpected phone destination.'
    }
    Assert-PhonePath $Game $From
    for($attempt=0;;$attempt++) {
        try {
            [IO.Directory]::Move($From,$To)
            return
        } catch {
            $code=$_.Exception.GetBaseException().HResult -band 65535
            if($attempt -ge 5 -or $code -notin 5,32,33 -or (Test-Path -LiteralPath $To)){throw}
            Start-Sleep -Milliseconds (80 * ($attempt+1))
            Assert-PhoneContents $Game $From $Files
        }
    }
}
function Publish-PhoneFiles([string]$Root,[string]$Game,[bool]$Install,[scriptblock]$Commit,
                            [hashtable]$Inventory,[string]$InputDirectory,[switch]$Archive,[switch]$Strict) {
    $folder = Join-Path $Game 'ForagerCouch.Phones'
    if($Archive) { $folder += '.rollback' }
    if(!$InputDirectory) { $InputDirectory = Join-Path $Root 'companion' }
    $stage = Join-Path $Game ('.couch-phones-'+[guid]::NewGuid().ToString('N'))
    $present = Test-Path -LiteralPath $folder
    $files = @{}
    if($Install -or $present) {
        try {
            $files = if($Inventory){$Inventory}else{Get-PhoneFiles $Root}
            if($present){Assert-PhoneContents $Game $folder $files}
        } catch {
            if($Install -or $Strict -or $Inventory){throw}
            Write-Warning "Leaving modified phone files intact. $_"
            & $Commit
            return
        }
    }
    if($Install -eq $present){ & $Commit; return }
    $owned=$false
    try {
        if($Install) {
            $null=New-Item -ItemType Directory -Path $stage -ErrorAction Stop
            $owned=$true
            Assert-PhonePath $Game $stage
            foreach($rel in $files.Keys) {
                $target = Join-Path $stage $rel
                [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target))
                [IO.File]::Copy((Join-Path $InputDirectory $rel),$target,$false)
            }
            Assert-PhoneContents $Game $stage $files
            Move-CouchPhoneFolder $Game $stage $folder $files
        } else {
            Move-CouchPhoneFolder $Game $folder $stage $files
            $owned=$true
        }
        try {
            & $Commit
        } catch {
            if($Install){
                Assert-PhoneContents $Game $folder $files
                Move-CouchPhoneFolder $Game $folder $stage $files
            } else {
                Assert-PhoneContents $Game $stage $files
                Move-CouchPhoneFolder $Game $stage $folder $files
            }
            throw
        }
    } finally {
        if($owned) {
            try { Clear-PhoneStage $Game $stage $files }
            catch { Write-Warning "Check staged phone files in $stage. $_" }
        }
    }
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
        @{ Digest=$hashes.PartyAlpha20; Label='2.0.0-alpha.20-dev'; File='Forager-Couch-2.0.0-alpha.20-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha19; Label='2.0.0-alpha.19-dev'; File='Forager-Couch-2.0.0-alpha.19-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha18; Label='2.0.0-alpha.18-dev'; File='Forager-Couch-2.0.0-alpha.18-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha17; Label='2.0.0-alpha.17-dev'; File='Forager-Couch-2.0.0-alpha.17-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha16; Label='2.0.0-alpha.16-dev'; File='Forager-Couch-2.0.0-alpha.16-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha15; Label='2.0.0-alpha.15-dev'; File='Forager-Couch-2.0.0-alpha.15-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha14; Label='2.0.0-alpha.14-dev'; File='Forager-Couch-2.0.0-alpha.14-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha13; Label='2.0.0-alpha.13-dev'; File='Forager-Couch-2.0.0-alpha.13-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha12; Label='2.0.0-alpha.12-dev'; File='Forager-Couch-2.0.0-alpha.12-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha11; Label='2.0.0-alpha.11-dev'; File='Forager-Couch-2.0.0-alpha.11-dev.rollback' }
        @{ Digest=$hashes.PartyAlpha10; Label='2.0.0-alpha.10-dev'; File='Forager-Couch-2.0.0-alpha.10-dev.rollback' }
        @{ Digest=$hashes.Phone03; Label='2.0.0-phone.03'; File='Forager-Couch-2.0.0-phone.03.rollback' }
        @{ Digest=$hashes.Phone04; Label='2.0.0-phone.04'; File='Forager-Couch-2.0.0-phone.04.rollback' }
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
            throw "The packaged DLL is still $($build.Label). Extract Forager-Couch.zip into a fresh folder."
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
    if($Action -eq 'Install') {
        # Verify the full input before writing even a rollback copy. Verify
        # the staged directory again before publishing it beside the DLL.
        $checked = Get-PhoneFiles $Root
        $bundle = Join-Path $Root 'companion'
        foreach($relative in $checked.Keys) {
            $inputFile = Join-Path $bundle $relative
            if((Get-CouchExisting $inputFile) -ne $checked[$relative]){
                throw "Missing or changed phone component $relative. Extract the complete ZIP again."
            }
        }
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
        if($Action -eq 'Rollback' -and $desired -in $hashes.PartyAlpha11,$hashes.PartyAlpha12) {
            Move-PreviousPhones $Root $game $true
        }
        $finish = {
            Assert-CouchClosed
            Publish-CouchFile $file $old $payload $desired {
                Publish-CouchFile $receipt $receiptBefore $record $receiptAfter
            }
        }
        # Alpha 13 was the first host in the stable directory. Use verified
        # copies and local renames so the extraction can be on another drive.
        # Each outer operation is undone if any inner step fails.
        $activeHost = Join-Path $game 'ForagerCouch.Phones'
        $savedHost = Join-Path $Root 'ForagerCouch.Phones.rollback'
        $priorDigest = if($Action -eq 'Install') { $old } else { $desired }
        $priorPhones = if($priorDigest -eq $hashes.PartyAlpha20) { $hashes.Phones20 }
                       elseif($priorDigest -eq $hashes.PartyAlpha19) { $hashes.Phones19 }
                       elseif($priorDigest -eq $hashes.PartyAlpha18) { $hashes.Phones18 }
                       elseif($priorDigest -eq $hashes.PartyAlpha17) { $hashes.Phones17 }
                       elseif($priorDigest -eq $hashes.PartyAlpha16) { $hashes.Phones16 }
                       elseif($priorDigest -eq $hashes.PartyAlpha15) { $hashes.Phones15 }
                       elseif($priorDigest -eq $hashes.PartyAlpha14) { $hashes.Phones14 }
                       elseif($priorDigest -eq $hashes.PartyAlpha13) { $hashes.Phones13 }
        if($Action -eq 'Install' -and $priorPhones) {
            $priorFiles = Read-PhoneInventory $game $activeHost $null
            if((Get-PhoneInventoryDigest $priorFiles) -ne $priorPhones){throw 'Unrecognised phone contents.'}
            Assert-CouchClosed
            $installHost = { Publish-PhoneFiles $Root $found.Path $true $finish }
            $swapHost = { Publish-PhoneFiles $Root $found.Path $false $installHost -Inventory $priorFiles }
            Publish-PhoneFiles $Root $Root $true $swapHost -Archive -Inventory $priorFiles -InputDirectory $activeHost
        } elseif($Action -eq 'Rollback' -and $priorPhones) {
            if($old -eq $desired) {
                & $finish
            } else {
                $priorFiles = Read-PhoneInventory $Root $savedHost $null
                if((Get-PhoneInventoryDigest $priorFiles) -ne $priorPhones){throw 'Unrecognised phone backup.'}
                Assert-CouchClosed
                $consumeHost = { Publish-PhoneFiles $Root $Root $false $finish -Archive -Inventory $priorFiles }
                $restoreHost = { Publish-PhoneFiles $Root $game $true $consumeHost -Inventory $priorFiles -InputDirectory $savedHost }
                Publish-PhoneFiles $Root $game $false $restoreHost -Strict
            }
        } else {
            Publish-PhoneFiles $Root $game ($Action -eq 'Install') $finish
        }
    } finally {
        Clear-CouchTemporary $payload $desired
        Clear-CouchTemporary $record $receiptAfter
    }
    if($Action -eq 'Install' -and $old -in $hashes.PartyAlpha11,$hashes.PartyAlpha12) {
        Move-PreviousPhones $Root $game $false
    }
    if($removing) { Write-Host 'Local co-op removed. Saves and backups preserved.' }
    elseif($Action -eq 'Rollback') { Write-Host "Forager Couch $($previous.Label) restored. Start Forager in Steam." }
    elseif($old -eq $desired) { Write-Host 'This release is already installed.' }
    else {
        Write-Host "Installed Forager Couch in $game."
        Write-Host 'Connect a controller before launching through Steam. Leave the controls at rest for auto-selection or choose Controller if prompted.'
        Write-Host 'Press Start on pad 2 once P1 can walk in a Classic world.'
        Write-Host 'Hold Select + Start on pad 2 for 3 seconds to share on trusted Wi-Fi. Scan the player QR code in the app or with a phone camera.'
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
