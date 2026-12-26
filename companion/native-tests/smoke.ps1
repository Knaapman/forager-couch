$ErrorActionPreference = 'Stop'
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'MSVC x86 toolset not found' }
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars32.bat'
$run = Join-Path $env:TEMP ('ForagerCompanion-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
Push-Location $run
try {
    cmd.exe /c ('"'+$vcvars+'" >nul && cl /nologo /DCOUCH_FOUR /DWIN32_LEAN_AND_MEAN /MT /W3 /EHsc /Gy /std:c++17 "'+$PSScriptRoot+'\export.cpp" /link /OPT:REF')
    if ($LASTEXITCODE -ne 0) { throw 'Native test failed to compile.' }
    & .\export.exe $run
    if ($LASTEXITCODE -ne 0) { throw 'Native test failed.' }
    $normal = Get-Content -Raw 'ForagerCouch\Companion\normal.json' | ConvertFrom-Json
    $covered = Get-Content -Raw 'ForagerCouch\Companion\covered.json' | ConvertFrom-Json
    $resume = Get-Content -Raw 'ForagerCouch\Companion\resume.json' | ConvertFrom-Json
    $newWorld = Get-Content -Raw 'ForagerCouch\Companion\new-world.json' | ConvertFrom-Json
    $boss = Get-Content -Raw 'ForagerCouch\Companion\state.json' | ConvertFrom-Json
    foreach ($snapshot in @($normal, $covered, $resume, $newWorld, $boss)) {
        if ($snapshot.PSObject.Properties.Name -contains 'language') { throw 'Unexpected language property in native snapshot.' }
    }
    if ($normal.players[1].color -ne '#ff7820' -or $normal.jobs[0].percent -ne 62 -or
        $normal.worldSession -cnotmatch '^[0-9a-f]{32}$' -or $normal.panels -ne 1 -or $normal.producerPid -le 0 -or
        $resume.worldSession -ne $normal.worldSession -or $covered.worldSession -ne $normal.worldSession -or
        $newWorld.worldSession -eq $normal.worldSession -or $boss.worldSession -ne $newWorld.worldSession -or
        $normal.players[1].seat -ne 4 -or $normal.players[0].energy -ne 75 -or $normal.coins -ne 12.5 -or
        $normal.items[0].count -ne 143 -or $normal.items[3].value -ne 1.5 -or $normal.items[3].useKind -ne 1 -or $normal.recipes[0].stations[1] -ne 3001 -or
        $normal.recipes[0].needs.'item-4' -ne 1 -or $normal.items[3].description -notlike '*quoted*' -or
        $normal.feats[0].name -ne '????' -or $normal.gear[0].name -ne 'Axe' -or
        $normal.skills[0].name -ne 'Industry' -or $normal.buildings[0].icon -ne 'furnace' -or
        $normal.players[0].effects[0].icon -ne 'potion' -or $normal.players[1].effects[0].seconds -ne 5 -or $normal.players[1].downed -ne $true -or
        $null -ne $normal.blocked -or $covered.blocked -ne 'story' -or $covered.recipes.Count -ne 0 -or
        $boss.blocked -ne 'boss' -or $boss.revision -le $normal.revision) { throw 'Unexpected snapshot' }
    if(Test-Path -LiteralPath "$PSScriptRoot\..\..\companion\server\server.mjs") {
        & "$PSScriptRoot\..\runtime\node.exe" "$PSScriptRoot\bridge.mjs" "$run\export.exe"
        if ($LASTEXITCODE -ne 0) { throw 'Phone to native interop failed.' }
    }
    Write-Host "Native fixture export passed. Test output: $run"
} finally { Pop-Location }
