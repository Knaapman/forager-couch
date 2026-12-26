# Run offline native fixtures sequentially. This script never deploys a DLL
# or starts the game. All controller reports and worlds are simulated.
[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
$worker=[System.Diagnostics.Process]::GetCurrentProcess()
$original=$worker.PriorityClass
try {
    $worker.PriorityClass='Idle'
    $total=0
    $required=@{input=49; bag=170; actor=94; view=61; motion=16; hud=27; craft=159; trade=26; place=32; save=31; backup=6; learn=10; xp=16; dig=10; meals=23; combat=25; buffs=15; spawn=8; party=33; saveParty=41; mealsParty=56}
    $suites=@('input','bag','actor','view','motion','hud','craft','trade','place','save','backup','learn','xp','dig','meals','combat','buffs','spawn','saveParty','mealsParty','party')
    foreach($part in $suites) {
        $name=$part -creplace 'Party$',''
        $script=Join-Path $PSScriptRoot ("couch_"+$name+"_test\run.cmd")
        if($part -eq 'motion') { $script=Join-Path $PSScriptRoot 'couch_view_test\motion.cmd' }
        if($part -eq 'hud') { $script=Join-Path $PSScriptRoot 'couch_view_test\hud.cmd' }
        $report=if($name -cne $part){@(& $script party)}else{@(& $script)}
        $exit=$LASTEXITCODE
        $passed=@($report | Where-Object {$_ -match '^PASS'}).Count
        if($exit -ne 0 -or $passed -lt $required[$part]) {
            $report | Write-Output
            throw "Offline $part test failed with status $exit"
        }
        $unit=if($passed -eq 1){'group'}else{'groups'}
        Write-Output "$part passed $passed $unit"
        $total+=$passed
    }
    $recovery=@(& (Join-Path $PSScriptRoot 'couch_save_test\Recover.ps1') -SelfTest)
    $recoveryChecks=@($recovery | Where-Object {$_ -match '^PASS'}).Count
    if($recoveryChecks -lt 2) { throw 'Offline recovery fixture returned too few passing checks' }
    Write-Output "recovery passed $recoveryChecks groups"
    $total+=$recoveryChecks
    $deploy=@(& (Join-Path $PSScriptRoot 'deploy_test\run.ps1'))
    $installedChecks=@($deploy | Where-Object {$_ -match '^PASS'}).Count
    if($installedChecks -lt 42) { throw 'Offline installer fixture returned too few passing checks' }
    Write-Output "deployment passed $installedChecks groups"
    $total+=$installedChecks
    Write-Output "All $($suites.Count+2) offline runs passed ($total group results across builds). This command checks simulated cases only."
} finally {
    $worker.PriorityClass=$original
}
