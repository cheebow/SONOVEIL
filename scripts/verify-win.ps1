#requires -Version 7.0
# SPDX-License-Identifier: AGPL-3.0-or-later
<#
.SYNOPSIS
    Runs the automatic Windows checks of SONOVEIL that need no audio device, no DAW and no user data.

.DESCRIPTION
    Uses what scripts\build-win.ps1 -Tests has built; it builds nothing and installs nothing. Every run works in a new
    folder under <BuildDir>-verify and sets TMP/TEMP there. The steps:

      1. identity    the VST3 class IDs, name and version in the bundle's moduleinfo.json are those of the released
                     macOS version (they never change: a project saved on one system opens on the other)
      2. tests       sonoveil_tests, every category in a process of its own with its own temporary folder, -TestsParallel at a
                     time; and that the plug-in does not contain the tests' file faults
      3. regression  sonoveil_render --regress: every factory preset against the measurements made on macOS
      4. pluginval   strictness 5 (-Strict: 10) on the built VST3 (while the regression renders)

    pluginval is an external tool. It is looked for in this order: -PluginvalPath, the environment variable PLUGINVAL, and
    ..\_tools\pluginval\<version>\pluginval.exe (or ..\..\_tools, for a work tree in ..\_work). If it is missing, the step
    fails: a check that did not run is never reported as passed. With -SkipPluginval it is recorded as not run, and the
    summary does not say that all passed.

    SONOVEIL's data folder, that of the series and the installed VST3 plug-ins are listed before and after the run (names, sizes,
    times, hashes); a difference fails the run. That detects a change; it does not prevent one.

    Results go to <BuildDir>-verify\<time>\results (summary.json). The exit code is 0 only if every step ran and passed.

.EXAMPLE
    pwsh -NoProfile -File scripts\verify-win.ps1
.EXAMPLE
    pwsh -NoProfile -File scripts\verify-win.ps1 -Strict
#>
[CmdletBinding()]
param(
    [string] $BuildDir = 'build\w',
    [string] $Config = 'Release',
    [switch] $Strict,
    [switch] $SkipPluginval,
    [string] $PluginvalPath = '',
    [string] $PluginvalVersion = '1.0.4',
    [string] $Vst3Path = '',
    [switch] $PluginvalSkipGui,
    [ValidateRange(1, 86400)] [int] $PluginvalTimeoutSec = 1800,
    [string] $PluginvalSeed = '',
    [ValidateRange(1, 86400)] [int] $TestsTimeoutSec = 1800,
    [ValidateRange(1, 64)] [int] $TestsParallel = 5
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { Write-Host 'verify-win: this script is for Windows' -ForegroundColor Red; exit 1 }

$repo = Split-Path -Parent $PSScriptRoot
$build = if ([IO.Path]::IsPathRooted($BuildDir)) { $BuildDir } else { Join-Path $repo $BuildDir }
$run = Join-Path ($build + '-verify') (Get-Date -Format 'yyyyMMdd-HHmmss')
$results = Join-Path $run 'results'
$temp = Join-Path $run 'tmp'
New-Item -ItemType Directory -Force -Path $results, $temp | Out-Null
$env:TMP = $temp; $env:TEMP = $temp

# The identities, written down here and not read from the bundle under test: the class IDs of the released macOS
# version, and those that follow from the Dev plug-in code.
$testProgram = Join-Path $build "sonoveil_tests_artefacts\$Config\sonoveil_tests.exe"
$renderProgram = Join-Path $build "sonoveil_render_artefacts\$Config\sonoveil_render.exe"
$identities = @{
    'SONOVEIL'     = @{ processor = 'ABCDEF019182FAEB43686277536E766C'; controller = 'ABCDEF011234ABCD43686277536E766C' }
    'SONOVEIL Dev' = @{ processor = 'ABCDEF019182FAEB43686277536E7664'; controller = 'ABCDEF011234ABCD43686277536E7664' }
}

function Get-FolderState([string[]] $Folders) {
    $lines = @()
    foreach ($folder in $Folders) {
        if (Test-Path -LiteralPath $folder) {
            Get-ChildItem -LiteralPath $folder -Recurse -Force -ErrorAction SilentlyContinue | Sort-Object FullName | ForEach-Object {
                $hash = if (-not $_.PSIsContainer -and $_.Length -lt 64MB) { (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash } else { '' }
                $lines += '{0}|{1}|{2:o}|{3}' -f $_.FullName, $(if ($_.PSIsContainer) { 'dir' } else { $_.Length }), $_.LastWriteTimeUtc, $hash
            }
        } else { $lines += "$folder|absent" }
    }
    $lines
}

# What a mistake could touch: listed before and after. SONOVEIL keeps presets and favourites in %APPDATA%\CHEEBOW\SONOVEIL.
function Get-UserDataState {
    Get-FolderState @((Join-Path $env:APPDATA 'CHEEBOW'), (Join-Path $env:APPDATA 'SONOVEIL'), (Join-Path $env:APPDATA 'SONOVEIL Dev'),
                      (Join-Path $env:APPDATA 'Application Support\SONOVEIL'), (Join-Path $env:APPDATA 'SONOVEIL.settings'), (Join-Path $env:APPDATA 'SONOVEIL Dev.settings'),
                      (Join-Path $env:CommonProgramFiles 'VST3'), (Join-Path $env:LOCALAPPDATA 'Programs\Common\VST3'))
}

$steps = @()
function Add-Step([string] $Name, [bool] $Ok, $Code, [int] $Pass, [int] $Fail, [int] $Seconds, [string] $Log) {
    $script:steps += [pscustomobject] @{ step = $Name; ok = $Ok; exit = $Code; pass = $Pass; fail = $Fail; seconds = $Seconds; log = $Log }
    Write-Host ('{0,-4} {1}  (exit {2}, {3} s, {4})' -f $(if ($Ok) { 'ok' } else { 'FAIL' }), $Name, $Code, $Seconds, $Log) -ForegroundColor $(if ($Ok) { 'Green' } else { 'Red' })
}

# Starts a program with each argument passed as it is (spaces, non-ASCII) and keeps its output
function Start-Watched([string] $Exe, [string[]] $Arguments, [string] $WorkDir, [int] $TimeoutSec, [string] $StdOut, [string] $StdErr, [string] $TempDir = '') {
    $info = [Diagnostics.ProcessStartInfo]::new($Exe)
    foreach ($a in $Arguments) { $info.ArgumentList.Add($a) }
    $info.WorkingDirectory = $WorkDir
    $info.UseShellExecute = $false
    $info.RedirectStandardOutput = $true
    $info.RedirectStandardError = $true
    $info.CreateNoWindow = $false
    if ($TempDir) { $info.Environment['TMP'] = $TempDir; $info.Environment['TEMP'] = $TempDir }
    $process = [Diagnostics.Process]::Start($info)
    [pscustomobject] @{ process = $process; out = $process.StandardOutput.ReadToEndAsync(); err = $process.StandardError.ReadToEndAsync()
                        started = Get-Date; timeoutSec = $TimeoutSec; stdout = $StdOut; stderr = $StdErr }
}

# Waits for it, and stops it (with its children, and nothing else) when it runs longer than its limit
function Complete-Watched($Run) {
    $left = [Math]::Max(0, $Run.timeoutSec - ((Get-Date) - $Run.started).TotalSeconds)
    $timedOut = -not $Run.process.WaitForExit([int] ($left * 1000))
    if ($timedOut) {
        & taskkill.exe /PID $Run.process.Id /T /F *> $null
        [void] $Run.process.WaitForExit(10000)
    }
    [void] [Threading.Tasks.Task]::WaitAll(@($Run.out, $Run.err), 10000)
    $(if ($Run.out.IsCompleted) { $Run.out.Result } else { '' }) | Set-Content -LiteralPath $Run.stdout -Encoding utf8 -NoNewline
    $(if ($Run.err.IsCompleted) { $Run.err.Result } else { '' }) | Set-Content -LiteralPath $Run.stderr -Encoding utf8 -NoNewline
    [pscustomobject] @{ timedOut = $timedOut; exit = $(if ($timedOut) { $null } else { $Run.process.ExitCode }) }
}

function Invoke-Watched([string] $Exe, [string[]] $Arguments, [string] $WorkDir, [int] $TimeoutSec, [string] $StdOut, [string] $StdErr) {
    Complete-Watched (Start-Watched $Exe $Arguments $WorkDir $TimeoutSec $StdOut $StdErr)
}

function Find-Pluginval {
    if ($PluginvalPath) { return [pscustomobject] @{ path = $PluginvalPath; from = '-PluginvalPath' } }
    if ($env:PLUGINVAL) { return [pscustomobject] @{ path = $env:PLUGINVAL; from = 'PLUGINVAL' } }
    # Next to the product, or one folder further up (a work tree in ..\_work\<name>)
    $parent = Split-Path -Parent $repo
    $candidates = @($parent, (Split-Path -Parent $parent)) | Where-Object { $_ } |
        ForEach-Object { Join-Path $_ "_tools\pluginval\$PluginvalVersion\pluginval.exe" }
    $existing = @($candidates | Where-Object { Test-Path -LiteralPath $_ -PathType Leaf })
    [pscustomobject] @{ path = $(if ($existing.Count) { $existing[0] } else { @($candidates)[0] }); from = 'series tools folder' }
}

function Find-Vst3 {
    if ($Vst3Path) { return $Vst3Path }
    $folder = Join-Path $build ('SONOVEIL_artefacts\' + $Config + '\VST3')
    $bundles = @(Get-ChildItem -LiteralPath $folder -Directory -Filter '*.vst3' -ErrorAction SilentlyContinue)
    if ($bundles.Count -eq 1) { return $bundles[0].FullName }
    $folder + '\<one bundle expected, found ' + $bundles.Count + '>'
}

$pluginvalRecord = $null
function Step-Pluginval([int] $Strictness) {
    $name = "pluginval strictness $Strictness on the built VST3" + $(if ($PluginvalSkipGui) { ' (no editor tests)' } else { '' })
    $folder = Join-Path $results 'pluginval'
    New-Item -ItemType Directory -Force -Path $folder | Out-Null
    $log = 'pluginval\stdout.txt'
    $started = Get-Date
    $reasons = @()
    $record = [ordered] @{ ok = $false; version = $null; expectedVersion = $PluginvalVersion; pluginval = $null; pluginvalFoundBy = $null; pluginvalSha256 = $null
                           target = $null; targetBinary = $null; targetSha256 = $null; plugin = $null; strictness = $Strictness
                           guiTestsRequested = (-not $PluginvalSkipGui); guiTestsRun = $false; randomSeed = $null
                           testsStarted = 0; testsCompleted = 0; tests = @(); skippedByPluginval = @(); failures = 0; timedOut = $false; timeoutSec = $PluginvalTimeoutSec
                           exit = $null; seconds = 0; reasons = @(); logFolder = $folder }

    $found = Find-Pluginval
    $record.pluginval = $found.path; $record.pluginvalFoundBy = $found.from
    $bundle = Find-Vst3
    $record.target = $bundle
    if (-not (Test-Path -LiteralPath $found.path -PathType Leaf)) { $reasons += "pluginval was not found ($($found.from): $($found.path))" }
    $binary = $null
    if (-not (Test-Path -LiteralPath $bundle -PathType Container)) { $reasons += "the VST3 bundle was not found ($bundle)" }
    else {
        $bundle = (Resolve-Path -LiteralPath $bundle).Path
        $record.target = $bundle
        $installed = Join-Path $env:CommonProgramFiles 'VST3'
        if ($bundle.StartsWith($installed, [StringComparison]::OrdinalIgnoreCase)) { $reasons += 'the VST3 is an installed one; only a built one is checked' }
        $inner = @(Get-ChildItem -LiteralPath (Join-Path $bundle 'Contents\x86_64-win') -File -Filter '*.vst3' -ErrorAction SilentlyContinue)
        if ($inner.Count -ne 1) { $reasons += 'the bundle does not hold exactly one x64 VST3 binary (Contents\x86_64-win\*.vst3)' }
        else { $binary = $inner[0].FullName; $record.targetBinary = $binary; $record.targetSha256 = (Get-FileHash -LiteralPath $binary -Algorithm SHA256).Hash.ToLowerInvariant() }
    }

    if ($reasons.Count -eq 0) {
        $record.pluginvalSha256 = (Get-FileHash -LiteralPath $found.path -Algorithm SHA256).Hash.ToLowerInvariant()
        $v = Invoke-Watched $found.path @('--version') $folder 60 (Join-Path $folder 'version.txt') (Join-Path $folder 'version-stderr.txt')
        $versionText = (Get-Content -LiteralPath (Join-Path $folder 'version.txt') -Raw -Encoding utf8)
        if ($versionText -match 'pluginval\s*-\s*(\S+)') { $record.version = $Matches[1] }
        if ($v.timedOut -or $v.exit -ne 0 -or -not $record.version) { $reasons += 'pluginval --version did not answer' }
        elseif ($PluginvalVersion -and $record.version -ne $PluginvalVersion) { $reasons += "pluginval is version $($record.version), expected $PluginvalVersion" }
    }

    if ($reasons.Count -eq 0) {
        $arguments = @('--strictness-level', "$Strictness", '--verbose', '--output-dir', $folder)
        if ($PluginvalSkipGui) { $arguments += '--skip-gui-tests' }
        if ($PluginvalSeed) { $arguments += @('--random-seed', $PluginvalSeed) }
        $arguments += @('--validate', $bundle)
        ($arguments -join "`n") | Set-Content -LiteralPath (Join-Path $folder 'arguments.txt') -Encoding utf8
        $r = Invoke-Watched $found.path $arguments $folder $PluginvalTimeoutSec (Join-Path $folder 'stdout.txt') (Join-Path $folder 'stderr.txt')
        $record.timedOut = $r.timedOut; $record.exit = $r.exit
        $text = @(Get-Content -LiteralPath (Join-Path $folder 'stdout.txt') -Encoding utf8)
        $startedTests = @($text | Where-Object { $_ -match '^Starting tests in: ' } | ForEach-Object { ($_ -replace '^Starting tests in: (pluginval / )?', '') -replace '\.\.\.$', '' -replace ' located in: .*$', '' })
        $record.testsStarted = $startedTests.Count
        $record.testsCompleted = @($text | Where-Object { $_ -match '^Completed tests in ' }).Count
        $record.tests = $startedTests
        $record.skippedByPluginval = @($text | Where-Object { $_ -match '^INFO: Skipping ' } | ForEach-Object { ($_ -replace '^INFO: Skipping ', '').Trim() } | Select-Object -Unique)
        $record.failures = @($text | Where-Object { $_ -match '^!!! |\*\*\* FAILED' }).Count
        $record.guiTestsRun = @($startedTests | Where-Object { $_ -match '^Editor' }).Count -gt 0
        $seed = @($text | Where-Object { $_ -match '^Random seed: ' }) | Select-Object -First 1
        if ($seed) { $record.randomSeed = ($seed -replace '^Random seed: ', '').Trim() }
        $pluginLine = @($text | Where-Object { $_ -match '^Testing plugin: ' }) | Select-Object -First 1
        if ($pluginLine) { $record.plugin = ($pluginLine -replace '^Testing plugin: ', '').Trim() }
        $foundLine = @($text | Where-Object { $_ -match '^Num plugins found: ' }) | Select-Object -First 1
        $numFound = if ($foundLine) { [int] (($foundLine -replace '^Num plugins found: ', '').Trim()) } else { 0 }
        $last = @($text | Where-Object { $_.Trim() }) | Select-Object -Last 1

        if ($r.timedOut) { $reasons += "stopped after $PluginvalTimeoutSec s (the watch of this script)" }
        elseif ($r.exit -ne 0) { $reasons += "exit code $($r.exit)" }
        if ($numFound -lt 1) { $reasons += 'pluginval found no plug-in in the bundle' }
        if ($record.testsStarted -lt 5) { $reasons += "only $($record.testsStarted) tests started: not a real run" }
        if ($record.testsStarted -ne $record.testsCompleted) { $reasons += "$($record.testsStarted) tests started but $($record.testsCompleted) completed" }
        if ($record.failures -gt 0) { $reasons += "$($record.failures) failure lines in the log" }
        if ($last -ne 'SUCCESS') { $reasons += 'the log does not end with SUCCESS' }
        if (@($text | Where-Object { $_ -match "Strictness level: $Strictness\s*$" }).Count -eq 0) { $reasons += 'the log does not confirm the strictness level' }
        if ((-not $PluginvalSkipGui) -and (-not $record.guiTestsRun)) { $reasons += 'the editor tests were asked for but did not run' }
    }

    $record.seconds = [int] ((Get-Date) - $started).TotalSeconds
    $record.reasons = $reasons
    $record.ok = ($reasons.Count -eq 0)
    $script:pluginvalRecord = [pscustomobject] $record
    Add-Step $name $record.ok $record.exit $record.testsCompleted $record.failures $record.seconds $log
    foreach ($reason in $reasons) { Write-Host "     $reason" -ForegroundColor Red }
}

function Step-Identity {
    $started = Get-Date
    $problems = @()
    $bundle = Find-Vst3
    $file = Join-Path $bundle 'Contents\Resources\moduleinfo.json'
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { $problems += "no moduleinfo.json in the bundle ($bundle)" }
    else {
        # moduleinfo.json is JSON5 (trailing commas): read the values with patterns, not with ConvertFrom-Json
        $text = Get-Content -LiteralPath $file -Raw -Encoding utf8
        Copy-Item -LiteralPath $file -Destination (Join-Path $results 'moduleinfo.json')
        $name = [IO.Path]::GetFileNameWithoutExtension($bundle)
        $version = if ((Get-Content -LiteralPath (Join-Path $repo 'CMakeLists.txt') -Raw) -match 'project\(SONOVEIL VERSION (\d+\.\d+\.\d+)') { $Matches[1] } else { '?' }
        $cids = @([regex]::Matches($text, '"CID"\s*:\s*"([0-9A-Fa-f]{32})"') | ForEach-Object { $_.Groups[1].Value.ToUpperInvariant() })
        $names = @([regex]::Matches($text, '"Name"\s*:\s*"([^"]*)"') | ForEach-Object { $_.Groups[1].Value } | Select-Object -Unique)
        $versions = @([regex]::Matches($text, '"Version"\s*:\s*"([^"]*)"') | ForEach-Object { $_.Groups[1].Value } | Select-Object -Unique)
        if (-not $identities.ContainsKey($name)) { $problems += "unknown product name '$name'" }
        else {
            $want = @($identities[$name].processor, $identities[$name].controller)
            if ($cids.Count -ne 2 -or $cids[0] -cne $want[0] -or $cids[1] -cne $want[1]) { $problems += "class IDs $($cids -join ', '), expected $($want -join ', ')" }
        }
        if ($names -cnotcontains $name) { $problems += "the name '$name' is not in moduleinfo.json" }
        if ($versions -cnotcontains $version) { $problems += "version $($versions -join ', '), expected $version" }
    }
    $(if ($problems.Count) { $problems } else { 'ok' }) | Set-Content -LiteralPath (Join-Path $results 'identity.txt') -Encoding utf8
    Add-Step 'identity: class IDs, name and version' ($problems.Count -eq 0) $null 0 $problems.Count ([int] ((Get-Date) - $started).TotalSeconds) 'identity.txt'
    $problems | ForEach-Object { Write-Host "     $_" -ForegroundColor Red }
}

function Step-Tests {
    $started = Get-Date
    if (-not (Test-Path -LiteralPath $testProgram -PathType Leaf)) {
        Add-Step 'tests (sonoveil_tests)' $false $null 0 1 0 "not built: scripts\build-win.ps1 -Tests ($testProgram)"
        return
    }
    $folder = Join-Path $results 'tests'
    New-Item -ItemType Directory -Force -Path $folder | Out-Null
    # The program itself says which categories there are: a new one cannot be left out
    $list = Invoke-Watched $testProgram @('--list-categories') $folder 60 (Join-Path $folder '_categories.txt') (Join-Path $folder '_categories-stderr.txt')
    $categories = @(Get-Content -LiteralPath (Join-Path $folder '_categories.txt') -Encoding utf8 | ForEach-Object { $_.Trim() } | Where-Object { $_ })
    $waiting = [Collections.Generic.Queue[string]]::new()
    $categories | ForEach-Object { $waiting.Enqueue($_) }
    $running = @()
    $lines = @()
    $pass = 0; $fail = 0; $bad = 0
    while ($waiting.Count -or $running.Count) {
        while ($waiting.Count -and $running.Count -lt $TestsParallel) {
            $name = $waiting.Dequeue()
            $own = Join-Path $temp "tests-$name"
            New-Item -ItemType Directory -Force -Path $own | Out-Null
            $running += [pscustomobject] @{ name = $name; run = (Start-Watched $testProgram @($name) $folder $TestsTimeoutSec (Join-Path $folder "$name.txt") (Join-Path $folder "$name-stderr.txt") $own) }
        }
        $ended = @($running | Where-Object { $_.run.process.HasExited -or ((Get-Date) - $_.run.started).TotalSeconds -ge $TestsTimeoutSec })
        if (-not $ended.Count) { Start-Sleep -Milliseconds 100; continue }
        foreach ($item in $ended) {
            $r = Complete-Watched $item.run
            # The line with the count is required: a program that ends at once with 0 and says nothing has tested nothing
            $summary = @(Get-Content -LiteralPath (Join-Path $folder "$($item.name).txt") -Encoding utf8 | Where-Object { $_ -match '^SONOVEIL tests: \d+ passed, \d+ failed' }) | Select-Object -Last 1
            $p = 0; $f = 0
            if ($summary -match '(\d+) passed, (\d+) failed') { $p = [int] $Matches[1]; $f = [int] $Matches[2] }
            $good = (-not $r.timedOut) -and $r.exit -eq 0 -and $p -gt 0 -and $f -eq 0
            if (-not $good) { $bad++ }
            $pass += $p; $fail += $f
            $lines += '{0,-4} {1,-14} {2} passed, {3} failed, exit {4}' -f $(if ($good) { 'ok' } else { 'FAIL' }), $item.name, $p, $f, $(if ($r.timedOut) { 'timeout' } else { $r.exit })
        }
        $running = @($running | Where-Object { $ended -notcontains $_ })
    }
    $lines | Sort-Object { $_.Substring(5) } | Set-Content -LiteralPath (Join-Path $results 'tests.txt') -Encoding utf8
    $lines | Where-Object { $_ -like 'FAIL*' } | ForEach-Object { Write-Host "     $_" -ForegroundColor Red }
    Add-Step "tests (sonoveil_tests, $($categories.Count) categories)" ($list.exit -eq 0 -and $categories.Count -ge 18 -and $bad -eq 0 -and $fail -eq 0) $(if ($bad) { 1 } else { 0 }) $pass $fail ([int] ((Get-Date) - $started).TotalSeconds) 'tests.txt'
}

function Start-Regression {
    if (-not (Test-Path -LiteralPath $renderProgram -PathType Leaf)) { return $null }
    $own = Join-Path $temp 'regression'
    New-Item -ItemType Directory -Force -Path $own | Out-Null
    Start-Watched $renderProgram @('--regress', (Join-Path $repo 'Tests\baselines\render_metrics.json')) $results $TestsTimeoutSec (Join-Path $results 'regression.txt') (Join-Path $results 'regression-stderr.txt') $own
}

function Complete-Regression($Run) {
    $name = 'sound regression (the factory presets against the macOS measurements)'
    if ($null -eq $Run) { Add-Step $name $false $null 0 1 0 "not built: scripts\build-win.ps1 -Tests ($renderProgram)"; return }
    $r = Complete-Watched $Run
    $cases = 0; $fail = 1
    if ((Get-Content -LiteralPath (Join-Path $results 'regression.txt') -Raw -Encoding utf8) -match 'regression: (\d+) case\(s\), (\d+) failure\(s\)') { $cases = [int] $Matches[1]; $fail = [int] $Matches[2] }
    Add-Step $name ((-not $r.timedOut) -and $r.exit -eq 0 -and $cases -gt 0 -and $fail -eq 0) $r.exit ($cases - $fail) $fail ([int] ((Get-Date) - $Run.started).TotalSeconds) 'regression.txt'
}

function Step-NoTestHooks {
    $started = Get-Date
    $cmake = Get-Command cmake.exe -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty Source
    if (-not $cmake) {
        $cache = Join-Path $build 'CMakeCache.txt'
        if ((Test-Path -LiteralPath $cache) -and ((Get-Content -LiteralPath $cache -Raw) -match '(?m)^CMAKE_COMMAND:INTERNAL=(.+?)\r?$')) { $cmake = $Matches[1] }
    }
    $binary = @(Get-ChildItem -LiteralPath (Join-Path (Find-Vst3) 'Contents\x86_64-win') -File -Filter '*.vst3' -ErrorAction SilentlyContinue)
    if (-not $cmake -or $binary.Count -ne 1) { Add-Step 'no test hooks in the plug-in' $false $null 0 1 0 'cmake or the VST3 binary was not found'; return }
    $r = Invoke-Watched $cmake @("-DCONTROL=$testProgram", "-DBINARIES=$($binary[0].FullName)", '-P', (Join-Path $repo 'Tests\no_test_hooks.cmake')) `
                        $results 300 (Join-Path $results 'no-test-hooks-stdout.txt') (Join-Path $results 'no-test-hooks.txt')
    Add-Step 'no test hooks in the plug-in' ((-not $r.timedOut) -and $r.exit -eq 0) $r.exit 0 $(if ($r.exit -eq 0) { 0 } else { 1 }) ([int] ((Get-Date) - $started).TotalSeconds) 'no-test-hooks.txt'
}

$before = Get-UserDataState
Step-Identity
Step-Tests
Step-NoTestHooks
$regression = Start-Regression
if (-not $SkipPluginval) { Step-Pluginval $(if ($Strict) { 10 } else { 5 }) }
Complete-Regression $regression
$after = Get-UserDataState
$same = -not (Compare-Object @($before) @($after))
$before | Set-Content -LiteralPath (Join-Path $results 'userdata-before.txt') -Encoding utf8
$after | Set-Content -LiteralPath (Join-Path $results 'userdata-after.txt') -Encoding utf8
Write-Host ('{0,-4} the user''s data and the installed plug-ins are unchanged' -f $(if ($same) { 'ok' } else { 'FAIL' })) -ForegroundColor $(if ($same) { 'Green' } else { 'Red' })

$notRun = @()
if ($SkipPluginval) { $notRun += 'pluginval' }
$stepsPassed = $same -and (@($steps | Where-Object { -not $_.ok }).Count -eq 0)
$allPassed = $stepsPassed -and (-not $SkipPluginval)
[pscustomobject] @{ steps = $steps; pluginval = $pluginvalRecord; notRun = $notRun; userDataUnchanged = $same; allPassed = $allPassed } |
    ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $results 'summary.json') -Encoding utf8
if ($notRun.Count) { Write-Host "not run: $($notRun -join ', ')" -ForegroundColor Yellow }
Write-Host "results: $results"
if (-not $allPassed) { exit 1 }
