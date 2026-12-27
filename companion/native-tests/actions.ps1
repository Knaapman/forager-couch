$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..\..\native").ProviderPath
$tests=(Resolve-Path "$PSScriptRoot\..\..\tools\gametest").ProviderPath
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$vars=Join-Path $vs 'VC\Auxiliary\Build\vcvars32.bat'
$run=Join-Path $env:TEMP ('actions-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$previous=$env:LOCALAPPDATA
$env:LOCALAPPDATA=$run
Push-Location $run
try{
    $base='"'+$vars+'" >nul && cl /nologo /W3 /EHsc /std:c++17 /DWIN32_LEAN_AND_MEAN /DCOUCH_FOUR /Gy /I"'+$root+'\src" /I"'+$root+'\third_party\minhook\include" /I"'+$tests+'"'
    foreach ($name in 'rows','use','craft'){
        $line=$base+' /Fe:'+ $name+'.exe "'+$PSScriptRoot+'\phone-'+$name+'.cpp"'
        if($name -eq 'use') {
            $line+=' /FI"'+$tests+'\couch_meals_test\decision_time.h" "'+$tests+'\couch_bag_test\menu.cpp"'
        }
        & cmd.exe /d /c ($line+' /link /OPT:REF')
        if($LASTEXITCODE) {throw 'Compilation failed'}
        & ".\$name.exe"
        if($LASTEXITCODE) {throw "Handler test failed for $name"}
    }
} finally { Pop-Location; $env:LOCALAPPDATA=$previous }
