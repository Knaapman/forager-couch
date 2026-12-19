# Builds native\build\version.dll (x86, static CRT) with the MSVC x86 toolset.
# Use -Lab only for a test build with local simulated controllers and diagnostics.
param(
    [switch]$Lab,
    [switch]$Study,
    [string]$Version = '',
    [ValidateRange(1,16)][int]$Jobs = 6
)
$ErrorActionPreference = 'Stop'

if (-not $Version) {
    $Version = if ($Study) { 'couch-1.3.0-study' } elseif ($Lab) { 'couch-1.3.0-lab' } else { 'couch-1.3.0-dev' }
}
$Version = $Version.Trim() -replace '^v', ''
if ($Version -notmatch '^[0-9A-Za-z.+-]+$') { throw "bad version '$Version'" }  # it goes into a C string literal

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'MSVC x86 toolset not found (Visual Studio Build Tools with C++ workload).' }
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars32.bat'

$root = $PSScriptRoot
$out = Join-Path $root 'build'
if ($Lab -and $Study) { throw 'Choose one diagnostic build.' }
if ($Lab) { $out = Join-Path $root 'lab' }
if ($Study) { $out = Join-Path $root 'study' }
New-Item -ItemType Directory -Force $out | Out-Null

$mh = Join-Path $root 'third_party\minhook'
# Explicit entry points prevent unused upstream networking, graphics and
# generated map data from reaching either DLL. pack_couch.py uses the same list.
$defines = ''
if ($Study) { $defines = '/DCOUCH_GROWTH_STUDY' }
$units = @(Get-Content (Join-Path $root 'local-sources.txt'))
if ($Lab) {
    if (!(Test-Path (Join-Path $root 'lab-sources.txt'))) {
        throw 'Diagnostic tools are not in the public package. Omit -Lab to build couch co-op.'
    }
    $defines = '/DCOUCH_INPUT_TEST' 
    $units += Get-Content (Join-Path $root 'lab-sources.txt')
}
$sources = @($units | ForEach-Object { "$root\src\$_" })
$sources += @(
    "$mh\src\hook.c", "$mh\src\buffer.c", "$mh\src\trampoline.c", "$mh\src\hde\hde32.c"
)
$sources = $sources | ForEach-Object { '"' + $_ + '"' }
# cl runs in native/build or native/lab. Keep the repeated paths relative
# so a nested extraction folder does not exceed cmd.exe's command limit.
$sourceArgs = ($sources -join ' ').Replace(($root + '\'), '..\')
$cl = "cl /MP$Jobs $defines /I""$root\src"" /nologo /O2 /MT /W3 /EHsc /std:c++17 /DWIN32_LEAN_AND_MEAN /DNDEBUG /DCOOP_VERSION=\`"$Version\`" " +
      "/I`"$mh\include`" /Fo`"$out\\`" " + $sourceArgs +
      " /LD /Fe`"$out\version.dll`" /link /DEF:`"$root\src\version.def`" /SAFESEH:NO"
Push-Location $out
try { cmd /c "`"$vcvars`" >nul && $cl"
} finally { Pop-Location }
if ($LASTEXITCODE -ne 0) { throw "build failed ($LASTEXITCODE)" }
Write-Host "built $out\version.dll ($Version)"
if (!$Lab -and !$Study) {
    $package = Join-Path $out 'version.dll'
    (Get-FileHash $package).Hash | Set-Content "$package.sha256" -Encoding Ascii
}
