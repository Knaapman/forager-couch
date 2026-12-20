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
    $required=@{input=18; bag=136; actor=81; view=21; craft=58; trade=12; place=11; save=29; backup=6; learn=10; xp=16; dig=10; meals=15; combat=25; buffs=15; spawn=8}
    foreach($part in 'input','bag','actor','view','craft','trade','place','save','backup','learn','xp','dig','meals','combat','buffs','spawn') {
        $script=Join-Path $PSScriptRoot ("couch_"+$part+"_test\run.cmd")
        $report=@(& $script)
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
    $deploy=@(& (Join-Path $PSScriptRoot 'deploy_test\run.ps1'))
    $installedChecks=@($deploy | Where-Object {$_ -match '^PASS'}).Count
    if($installedChecks -lt 17) { throw 'Offline installer fixture returned too few passing checks' }
    Write-Output "deployment passed $installedChecks groups"
    $total+=$installedChecks
    Write-Output "All seventeen offline suites passed ($total groups). This command checks simulated cases only."
} finally {
    $worker.PriorityClass=$original
}
