# Run from Windows PowerShell with a VS x86 C++ toolset installed.
# Build the test and stage the release layout only in a new TEMP directory.
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
$package = Split-Path -Parent $PSScriptRoot
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'MSVC x86 toolset not found' }
$vars = Join-Path $vs 'VC\Auxiliary\Build\vcvars32.bat'
$run = Join-Path $env:TEMP ('Couch Phones ' + [guid]::NewGuid().ToString('N'))
$bundle = Join-Path $run 'ForagerCouch.Phones'
$local = Join-Path $run 'temp-profile'
$varsToSave = @('LOCALAPPDATA','NODE_OPTIONS','NODE_PATH','NODE_USE_ENV_PROXY','NODE_COMPILE_CACHE')
$previous = @{}
foreach ($key in $varsToSave) { $previous[$key] = [Environment]::GetEnvironmentVariable($key,'Process') }
New-Item -ItemType Directory -Path $run | Out-Null
Push-Location -LiteralPath $run
try {
    New-Item -ItemType Directory -Path $local,$bundle | Out-Null
    foreach ($key in $varsToSave) { [Environment]::SetEnvironmentVariable($key,$null,'Process') }
    $env:LOCALAPPDATA = $local
    foreach ($folder in 'runtime','public','server') {
        Copy-Item -LiteralPath (Join-Path $package $folder) -Destination $bundle -Recurse
    }
    $dist = Join-Path $bundle 'dist'
    New-Item -ItemType Directory -Path $dist | Out-Null
    Copy-Item -LiteralPath (Join-Path $package 'dist\CouchCompanion.apk') -Destination $dist
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'phone-host.mjs') -Destination $run
    $command = '"' + $vars + '" >nul && cl /nologo /W3 /EHsc /std:c++17 /DWIN32_LEAN_AND_MEAN /DCOUCH_FOUR /MT /Fe:phone-host.exe "' + $PSScriptRoot + '\phone-host.cpp"'
    & cmd.exe /d /c $command
    if ($LASTEXITCODE) { throw 'Host fixture failed to compile.' }
    & (Join-Path $bundle 'runtime\node.exe') (Join-Path $run 'phone-host.mjs')
    if ($LASTEXITCODE) { throw 'Native host test failed.' }
    Write-Output "PASS native phone host in $run"
} finally {
    Pop-Location
    foreach ($key in $varsToSave) { [Environment]::SetEnvironmentVariable($key,$previous[$key],'Process') }
}
