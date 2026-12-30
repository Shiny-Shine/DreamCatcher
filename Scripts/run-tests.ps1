<#
.SYNOPSIS
DreamCatcher 자동 검사를 실행하고 결과를 요약합니다. 게임 파일이나 에셋은 저장하지 않습니다.

.EXAMPLE
.\Scripts\run-tests.ps1
모든 검사를 실행합니다.

.EXAMPLE
.\Scripts\run-tests.ps1 -Filter DreamCatcher.Difficulty
이름이 DreamCatcher.Difficulty로 시작하는 검사만 실행합니다.
#>
param([string]$Filter = 'DreamCatcher')

$ErrorActionPreference = 'Stop'
$project = (Resolve-Path (Join-Path $PSScriptRoot '..\DreamCatcher.uproject')).Path
$root = Split-Path $project

$editor = $env:DC_UNREAL_EDITOR_CMD
if (-not $editor) {
    $version = (Get-Content -LiteralPath $project -Raw -Encoding UTF8 | ConvertFrom-Json).EngineAssociation
    $manifest = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
    if (Test-Path -LiteralPath $manifest) {
        $install = (Get-Content -LiteralPath $manifest -Raw -Encoding UTF8 | ConvertFrom-Json).InstallationList |
            Where-Object { $_.AppName -eq "UE_$version" } | Select-Object -First 1
        if ($install) { $editor = Join-Path $install.InstallLocation 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe' }
    }
    # 런처 설치 정보가 없는 PC에서는 프로젝트의 상위 폴더에서 UE_<버전>을 찾습니다.
    for ($folder = Split-Path $root; -not $editor -and $folder; $folder = Split-Path $folder) {
        $candidate = Join-Path $folder "UE_$version\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
        if (Test-Path -LiteralPath $candidate) { $editor = $candidate }
    }
}
if (-not $editor -or -not (Test-Path -LiteralPath $editor)) {
    throw 'UnrealEditor-Cmd.exe를 찾지 못했습니다. 환경 변수 DC_UNREAL_EDITOR_CMD에 전체 경로를 지정하세요.'
}

$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$report = Join-Path $root "Saved\Automation\Run_$stamp"
$log = Join-Path $root "Saved\Logs\Tests_$stamp.log"
# 임시 월드를 만드는 검사는 -DCIsolatedTests가 있는 별도 프로세스에서만 실행됩니다.
$arguments = @(
    "`"$project`"", "-ExecCmds=`"Automation RunTests $Filter;Quit`"", '-TestExit="Automation Test Queue Empty"',
    "-ReportExportPath=`"$report`"", "-abslog=`"$log`"", '-DCIsolatedTests', '-unattended', '-nullrhi', '-nosound',
    '-nosplash', '-nopause', '-SCCProvider=None'
)
Write-Host "검사를 실행합니다: $Filter"
$process = Start-Process -FilePath $editor -ArgumentList $arguments -Wait -PassThru -NoNewWindow -RedirectStandardOutput "$log.out"
Remove-Item -LiteralPath "$log.out" -ErrorAction SilentlyContinue

$index = Join-Path $report 'index.json'
if (-not (Test-Path -LiteralPath $index)) {
    $crash = Select-String -LiteralPath $log -Pattern 'Assertion failed:|Fatal error|Unhandled Exception' | Select-Object -First 1
    if ($crash) {
        $last = Select-String -LiteralPath $log -Pattern 'Test Started\..*Path=\{(.+?)\}' | Select-Object -Last 1
        Write-Host "검사 도중 에디터가 멈췄습니다. 마지막 검사: $(if ($last) { $last.Matches[0].Groups[1].Value })"
        Write-Host "  $($crash.Line)"
    } else {
        Write-Host '실행된 검사가 없습니다. -Filter의 이름을 확인하세요.'
    }
    Write-Host "로그: $log"
    exit 1
}
$result = Get-Content -LiteralPath $index -Raw -Encoding UTF8 | ConvertFrom-Json
$passed = $result.succeeded + $result.succeededWithWarnings
$total = $passed + $result.failed + $result.notRun
Write-Host "통과 $passed / 전체 $total (경고 포함 통과 $($result.succeededWithWarnings), 실패 $($result.failed), 실행 안 됨 $($result.notRun))"
foreach ($test in $result.tests | Where-Object { $_.state -eq 'Fail' }) {
    Write-Host "실패: $($test.fullTestPath)"
    foreach ($entry in $test.entries | Where-Object { $_.event.type -eq 'Error' }) { Write-Host "  $($entry.event.message)" }
}
Write-Host "보고서: $report"
if ($total -eq 0) { Write-Host '이름이 일치하는 검사가 없습니다.'; exit 1 }
exit [int]($result.failed -gt 0 -or $result.notRun -gt 0)
