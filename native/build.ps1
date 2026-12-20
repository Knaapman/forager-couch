# Builds native\build\version.dll (x86, static CRT) with the MSVC x86 toolset.
# Use -Lab only for a test build with local simulated controllers and diagnostics.
param(
    [switch]$Lab,
    [switch]$Study,
    [switch]$SourceManifestOnly,
    [string]$Version = '',
    [ValidateRange(1,16)][int]$Jobs = 6
)
$ErrorActionPreference = 'Stop'

if (-not $Version) {
    $Version = if ($Study) { 'couch-1.3.6-study' } elseif ($Lab) { 'couch-1.3.6-lab' } else { 'couch-1.3.6-dev' }
}
$Version = $Version.Trim() -replace '^v', ''
if ($Version -notmatch '^[0-9A-Za-z.+-]+$') { throw "bad version '$Version'" }  # it goes into a C string literal

$root = $PSScriptRoot
$mh = Join-Path $root 'third_party\minhook'
function Get-CouchBuildDigest([string]$Path) {
    $stream = [IO.File]::OpenRead($Path)
    $sha = [Security.Cryptography.SHA256]::Create()
    try { [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','') }
    finally { $stream.Dispose(); $sha.Dispose() }
}
function Get-CouchSourceManifest {
    # Match the packager's explicit local entry points, local header closure
    # and bundled MinHook sources. No environment-specific paths or Git data.
    $paths = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach($name in 'build.ps1','local-sources.txt','src/version.def','third_party/minhook/LICENSE.txt') {
        [void]$paths.Add($name)
    }
    $queue = [Collections.Generic.Stack[string]]::new()
    $queue.Push('couch_spawn.h')
    foreach($unit in [IO.File]::ReadAllLines((Join-Path $root 'local-sources.txt'))) {
        if($unit -cnotmatch '^[A-Za-z0-9_]+\.cpp$') { throw "Unexpected source unit $unit" }
        $queue.Push($unit)
    }
    while($queue.Count) {
        $unit = $queue.Pop()
        if($unit -ceq 'MinHook.h') { continue }
        if($unit -cnotmatch '^[A-Za-z0-9_]+\.(cpp|h)$' -or $unit -match '_(png|wav)\.h$') {
            throw "Unexpected source or asset $unit"
        }
        if(!$paths.Add("src/$unit")) { continue }
        $text = [IO.File]::ReadAllText((Join-Path $root "src\$unit"))
        foreach($include in [regex]::Matches($text,'(?m)^\s*#\s*include\s*"([^"]+)"')) {
            $queue.Push($include.Groups[1].Value)
        }
    }
    foreach($sub in 'include','src') {
        foreach($item in Get-ChildItem -LiteralPath (Join-Path $mh $sub) -Recurse -File) {
            if($item.Extension -cin '.cpp','.c','.h','.inc','.def') {
                [void]$paths.Add($item.FullName.Substring($root.Length+1).Replace('\','/'))
            }
        }
    }
    [string[]]$names = @($paths)
    [Array]::Sort($names,[StringComparer]::Ordinal)
    foreach($name in $names) {
        $file = Get-Item -LiteralPath (Join-Path $root $name) -Force
        if($file.PSIsContainer -or ($file.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw "Unexpected native input $name"
        }
        $hash = Get-CouchBuildDigest $file.FullName
        "$hash  native/$name"
    }
}
if ($SourceManifestOnly) { Get-CouchSourceManifest; return }
$normal = !$Lab -and !$Study
if ($normal) { $inputs = @(Get-CouchSourceManifest) }

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'MSVC x86 toolset not found (Visual Studio Build Tools with C++ workload).' }
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars32.bat'

$out = Join-Path $root 'build'
if ($Lab -and $Study) { throw 'Choose one diagnostic build.' }
if ($Lab) { $out = Join-Path $root 'lab' }
if ($Study) { $out = Join-Path $root 'study' }
New-Item -ItemType Directory -Force $out | Out-Null

# Explicit entry points prevent unused upstream networking, graphics and
# generated map data from reaching either DLL. pack_couch.py uses the same list.
$defines = ''
if ($Study) { $defines = '/DCOUCH_GROWTH_STUDY' }
$units = @(Get-Content -LiteralPath (Join-Path $root 'local-sources.txt'))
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
Push-Location -LiteralPath $out
try { cmd /c "`"$vcvars`" >nul && $cl"
} finally { Pop-Location }
if ($LASTEXITCODE -ne 0) { throw "build failed ($LASTEXITCODE)" }
if ($normal) {
    $package = Join-Path $out 'version.dll'
    $after = @(Get-CouchSourceManifest)
    if(($inputs -join "`n") -cne ($after -join "`n")) {
        throw 'Native inputs changed while building. Finish editing and rebuild before packaging.'
    }
    $digest = Get-CouchBuildDigest $package
    $manifest = @("couch-manifest-v1  $Version","$digest  native/build/version.dll") + $after
    [IO.File]::WriteAllLines("$package.manifest",[string[]]$manifest,[Text.Encoding]::ASCII)
    [IO.File]::WriteAllText("$package.sha256",$digest + [Environment]::NewLine,[Text.Encoding]::ASCII)
}
Write-Host "built $out\version.dll ($Version)"
