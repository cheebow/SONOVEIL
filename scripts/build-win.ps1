#requires -Version 7.0
# SPDX-License-Identifier: AGPL-3.0-or-later
<#
.SYNOPSIS
    Builds SONOVEIL on Windows (x64, MSVC, Ninja): the VST3 and, with -Tests, the test program.

.DESCRIPTION
    A development build. One call does everything, so that no step is forgotten:
      1. finds Visual Studio (Build Tools) with vswhere and loads the x64 developer environment into this process
      2. shows the versions of MSVC, the Windows SDK, CMake and Ninja
      3. makes Git keep line endings as they are in the repository, for this process and its children only
         (CMake's FetchContent clones CheebowAudioKit-Shared, whose files are checked against SHA-256 values)
      4. configures (the arguments are passed one by one)
      5. checks the result: the shared library is the pinned one (kind=sdk), and nothing copies the built plug-in
      6. builds the targets and shows where the products are

    Nothing is installed or copied out of the build folder. Environment variables are changed in this process only.
    This script makes no distribution build, installer or signature.

.PARAMETER Config
    CMAKE_BUILD_TYPE. The default is Release.

.PARAMETER BuildDir
    The build folder, relative to the product folder (or absolute). The default is build\w (build\wr with
    -ReleaseIdentity). Keep it short: Windows paths are limited to 260 characters. A folder that was configured for the
    other identity or for another source folder is refused, unchanged.

.PARAMETER Target
    The targets to build. The default is SONOVEIL_VST3 (and, with -Tests,
    sonoveil_tests and sonoveil_render).

.PARAMETER Tests
    Also configure and build the test program (sonoveil_tests) and the renderer of the sound regression (sonoveil_render).

.PARAMETER ReleaseIdentity
    Build with the identity of the released product ("SONOVEIL" instead of "SONOVEIL Dev"), to compare the identifiers and the
    audio with the released version. Still a development build (About says Dev). Never install it.

.PARAMETER Parallel
    The number of parallel jobs. Lower it if the build runs out of memory.

.PARAMETER ConfigureOnly
    Configure and check, but do not build.

.PARAMETER LocalKit
    Development only: a checkout of the CheebowAudioKit development repository, used instead of the pinned
    CheebowAudioKit-Shared. Use a build folder of its own for it (the choice stays in CMakeCache.txt).

.EXAMPLE
    pwsh -NoProfile -File scripts\build-win.ps1 -Tests
.EXAMPLE
    pwsh -NoProfile -File scripts\build-win.ps1 -ReleaseIdentity
#>
[CmdletBinding()]
param(
    [ValidateSet('Release', 'Debug', 'RelWithDebInfo')]
    [string] $Config = 'Release',
    [string] $BuildDir = '',
    [string[]] $Target = @(),
    [switch] $Tests,
    [switch] $ReleaseIdentity,
    [ValidateRange(1, 64)]
    [int] $Parallel = 4,
    [switch] $ConfigureOnly,
    [string] $LocalKit = ''
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Stop-Build([string] $Message, [int] $Code = 1) {
    Write-Host "build-win: $Message" -ForegroundColor Red
    exit $Code
}

function Step([string] $Message) {
    Write-Host "==> $Message" -ForegroundColor Cyan
}

if (-not $IsWindows) { Stop-Build 'this script is for Windows (on macOS: scripts/build.sh)' }

$root = Split-Path -Parent $PSScriptRoot
if (-not $BuildDir) { $BuildDir = if ($ReleaseIdentity) { 'build\wr' } else { 'build\w' } }
$build = if ([System.IO.Path]::IsPathRooted($BuildDir)) { $BuildDir } else { Join-Path $root $BuildDir }
$build = [System.IO.Path]::GetFullPath($build)
# "pwsh -File" passes "a,b" as one string: split it here
$Target = @($Target | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ })
if ($Target.Count -eq 0) { $Target = @('SONOVEIL_VST3'); if ($Tests) { $Target += 'sonoveil_tests', 'sonoveil_render' } }
$localKitPath = ''
if ($LocalKit) {
    if (-not (Test-Path -LiteralPath (Join-Path $LocalKit 'cmake\CheebowProductBuild.cmake'))) { Stop-Build "-LocalKit: no CheebowAudioKit in '$LocalKit'" }
    $localKitPath = ([System.IO.Path]::GetFullPath($LocalKit)).TrimEnd('\').Replace('\', '/')
}
$testsValue = if ($Tests) { 'ON' } else { 'OFF' }
$devIdentityValue = if ($ReleaseIdentity) { 'OFF' } else { 'ON' }

# One build folder, one identity, one source folder: checked before anything in the folder is touched.
$existingCache = Join-Path $build 'CMakeCache.txt'
if (Test-Path -LiteralPath $existingCache -PathType Leaf) {
    $oldCache = Get-Content -LiteralPath $existingCache
    if ($oldCache -cnotcontains "SONOVEIL_DEV_IDENTITY:BOOL=$devIdentityValue") {
        Stop-Build "the build folder was not configured with SONOVEIL_DEV_IDENTITY=$devIdentityValue : name another one with -BuildDir. Nothing was changed in $build"
    }
    $cachedSource = @($oldCache | Where-Object { $_ -cmatch '^CMAKE_HOME_DIRECTORY:INTERNAL=' } | ForEach-Object { $_ -replace '^[^=]+=', '' })
    if ($cachedSource.Count -ne 1 -or [System.IO.Path]::GetFullPath($cachedSource[0]).TrimEnd('\') -ine $root.TrimEnd('\')) {
        Stop-Build "the build folder was configured for another source folder: name another one with -BuildDir. Nothing was changed in $build"
    }
}

# ---------------------------------------------------------------------------------------------------------------
# 1. The x64 developer environment of Visual Studio, in this process only
# ---------------------------------------------------------------------------------------------------------------
Step 'Visual Studio developer environment (x64)'
$programFilesX86 = [System.Environment]::GetEnvironmentVariable('ProgramFiles(x86)')
if (-not $programFilesX86) { Stop-Build 'the environment variable ProgramFiles(x86) is not set' }
$vswhere = Join-Path $programFilesX86 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) { Stop-Build 'vswhere.exe was not found: install Visual Studio Build Tools 2022 (C++ build tools)' }
$vsPath = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if ($LASTEXITCODE -ne 0 -or -not $vsPath) { Stop-Build 'no Visual Studio installation with the MSVC x64 tools was found' }
$vsPath = @($vsPath)[0]
$devCmd = Join-Path $vsPath 'Common7\Tools\VsDevCmd.bat'
if (-not (Test-Path -LiteralPath $devCmd)) { Stop-Build "VsDevCmd.bat was not found in $vsPath" }

# Run the batch file in a child cmd.exe and take over the environment it leaves behind (the batch file calls vswhere).
$env:PATH = (Split-Path -Parent $vswhere) + ';' + $env:PATH
$marker = '----build-win-environment----'
$devCmdLine = '"{0}" -no_logo -arch=x64 -host_arch=x64 && echo {1}&& set' -f $devCmd, $marker
$lines = & $env:ComSpec /d /s /c $devCmdLine
if ($LASTEXITCODE -ne 0) { Stop-Build 'the developer environment could not be loaded' }
$seen = $false
foreach ($line in $lines) {
    if (-not $seen) { if ($line.Trim() -eq $marker) { $seen = $true }; continue }
    $at = $line.IndexOf('=')
    if ($at -gt 0) { [System.Environment]::SetEnvironmentVariable($line.Substring(0, $at), $line.Substring($at + 1), 'Process') }
}
if (-not $seen) { Stop-Build 'the developer environment could not be read' }

# ---------------------------------------------------------------------------------------------------------------
# 2. The tools
# ---------------------------------------------------------------------------------------------------------------
Step 'Tools'
foreach ($tool in 'cl', 'link', 'rc', 'mt', 'cmake', 'ninja', 'git') {
    if (-not (Get-Command $tool -CommandType Application -ErrorAction SilentlyContinue)) { Stop-Build "$tool was not found in the developer environment" }
}
if ($env:VSCMD_ARG_TGT_ARCH -ne 'x64') { Stop-Build "the developer environment targets '$($env:VSCMD_ARG_TGT_ARCH)', not x64" }
if (-not $env:WindowsSDKVersion) { Stop-Build 'no Windows SDK was found in the developer environment' }
$clBanner = (& cl 2>&1 | ForEach-Object { "$_" } | Where-Object { $_ -match '\d+\.\d+\.\d+' } | Select-Object -First 1 | Out-String).Trim()
Write-Host "  Visual Studio : $($env:VSCMD_VER) ($vsPath)"
Write-Host "  MSVC          : $($env:VCToolsVersion) / $clBanner"
Write-Host "  Windows SDK   : $($env:WindowsSDKVersion.TrimEnd('\'))"
Write-Host "  CMake         : $((& cmake --version | Select-Object -First 1)) ($((Get-Command cmake -CommandType Application | Select-Object -First 1).Source))"
Write-Host "  Ninja         : $(& ninja --version)"
Write-Host "  Git           : $(& git --version)"
Write-Host "  Product       : $root"
Write-Host "  Build folder  : $build"

# ---------------------------------------------------------------------------------------------------------------
# 3. Git keeps line endings as they are (this process and its children only)
# ---------------------------------------------------------------------------------------------------------------
# Git for Windows converts LF to CRLF on checkout when core.autocrlf is true (the default of its installer). The
# files of CheebowAudioKit-Shared are checked against the SHA-256 values of its manifest, byte for byte, so the
# clone that CMake makes must not convert them. GIT_CONFIG_COUNT / GIT_CONFIG_KEY_n / GIT_CONFIG_VALUE_n add a
# setting for the Git processes that inherit this environment; entries that are already there are kept (ours is
# added after them, so it wins).
$count = 0
if ($env:GIT_CONFIG_COUNT) {
    if (-not [int]::TryParse($env:GIT_CONFIG_COUNT, [ref] $count) -or $count -lt 0) { Stop-Build "GIT_CONFIG_COUNT is '$($env:GIT_CONFIG_COUNT)', not a number" }
}
[System.Environment]::SetEnvironmentVariable("GIT_CONFIG_KEY_$count", 'core.autocrlf', 'Process')
[System.Environment]::SetEnvironmentVariable("GIT_CONFIG_VALUE_$count", 'false', 'Process')
$env:GIT_CONFIG_COUNT = [string] ($count + 1)
$autocrlf = (& git config --get core.autocrlf | Out-String).Trim()
if ($autocrlf -ne 'false') { Stop-Build "core.autocrlf is '$autocrlf' for the child processes, not false" }
Write-Host '  core.autocrlf : false (for this build only)'

# ---------------------------------------------------------------------------------------------------------------
# 4. Configure (each argument on its own: never several -D options in one string)
# ---------------------------------------------------------------------------------------------------------------
Step "Configure ($Config)"
$cmakeArgs = @(
    '-S', $root,
    '-B', $build,
    '-G', 'Ninja',
    "-DCMAKE_BUILD_TYPE=$Config",
    '-DCMAKE_C_COMPILER=cl',
    '-DCMAKE_CXX_COMPILER=cl',
    "-DSONOVEIL_BUILD_TESTS=$testsValue",
    '-DSONOVEIL_COPY_PLUGIN=OFF',
    '-DSONOVEIL_DISTRIBUTION_BUILD=OFF',
    '-DJUCE_COPY_PLUGIN_AFTER_BUILD=OFF',
    "-DSONOVEIL_DEV_IDENTITY=$devIdentityValue",
    '-DCHEEBOW_FORBID_PLUGIN_COPY=ON'
)
if ($localKitPath) { $cmakeArgs += "-DFETCHCONTENT_SOURCE_DIR_CHEEBOWAUDIOKIT=$localKitPath" }
& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { Stop-Build 'the configuration failed' $LASTEXITCODE }

# ---------------------------------------------------------------------------------------------------------------
# 5. Checks before anything is built
# ---------------------------------------------------------------------------------------------------------------
Step 'Checks'
$cachePath = Join-Path $build 'CMakeCache.txt'
if (-not (Test-Path -LiteralPath $cachePath)) { Stop-Build 'CMakeCache.txt is missing' }
$cache = Get-Content -LiteralPath $cachePath
# Exactly these lines (a value with anything after it does not count).
foreach ($line in 'SONOVEIL_COPY_PLUGIN:BOOL=OFF', 'SONOVEIL_DISTRIBUTION_BUILD:BOOL=OFF', "SONOVEIL_BUILD_TESTS:BOOL=$testsValue",
                  "SONOVEIL_DEV_IDENTITY:BOOL=$devIdentityValue", 'CHEEBOW_FORBID_PLUGIN_COPY:BOOL=ON', 'CMAKE_GENERATOR:INTERNAL=Ninja') {
    if ($cache -cnotcontains $line) { Stop-Build "CMakeCache.txt does not have the line '$line': stop (nothing was built)" }
}
if (@($cache | Where-Object { $_ -match '^JUCE_COPY_PLUGIN_AFTER_BUILD:[A-Z]+=' -and $_ -cne 'JUCE_COPY_PLUGIN_AFTER_BUILD:BOOL=OFF' }).Count -gt 0) {
    Stop-Build 'JUCE_COPY_PLUGIN_AFTER_BUILD is not OFF: stop (nothing was built)'
}
$cachedKit = @($cache | Where-Object { $_ -match '^FETCHCONTENT_SOURCE_DIR_CHEEBOWAUDIOKIT:[A-Z]+=.+' })
if (-not $localKitPath -and $cachedKit.Count -gt 0) {
    Stop-Build 'the build folder uses a local CheebowAudioKit: without -LocalKit this script builds from the pinned one only. Use another build folder'
}
Write-Host '  auto-copy     : OFF (CMakeCache.txt)'

# No step that copies the built plug-in was generated (JUCE's copy step runs copyDir.cmake).
$ninjaFiles = @(Get-ChildItem -LiteralPath $build -Filter '*.ninja' -File -Recurse)
if ($ninjaFiles.Count -eq 0) { Stop-Build 'no build.ninja was generated' }
$copySteps = @($ninjaFiles | Select-String -SimpleMatch -Pattern 'copyDir.cmake', 'Common Files/VST3', 'Common Files\VST3', 'Audio/Plug-Ins')
if ($copySteps.Count -gt 0) {
    $copySteps | Select-Object -First 5 | ForEach-Object { Write-Host "  $($_.Path):$($_.LineNumber)" }
    Stop-Build 'a plug-in copy step was generated: stop (nothing was built)'
}
Write-Host "  copy steps    : none ($($ninjaFiles.Count) Ninja file(s) searched)"

# The shared library: the pinned export, checked file by file by the configuration.
$kitPath = Join-Path $build 'sonoveil-kit-source.txt'
if (-not (Test-Path -LiteralPath $kitPath)) { Stop-Build 'sonoveil-kit-source.txt is missing: the shared library was not checked' }
$kit = @(Get-Content -LiteralPath $kitPath)
$kit | ForEach-Object { Write-Host "  kit           : $_" }
if ($localKitPath) {
    if (@($kit | Where-Object { $_ -cmatch '^kind=local-kit-(matching|different)$' }).Count -ne 1) { Stop-Build 'the shared library is not the local CheebowAudioKit given with -LocalKit' }
    Write-Host '  kit           : LOCAL development checkout (not the pinned Shared)' -ForegroundColor Yellow
}
elseif ($kit -cnotcontains 'kind=sdk') { Stop-Build 'the shared library is not the pinned CheebowAudioKit-Shared (kind=sdk expected)' }
Write-Host "  identity      : $(if ($ReleaseIdentity) { 'SONOVEIL (the released identity: for comparison only, never install it)' } else { 'SONOVEIL Dev' })"
if ($ConfigureOnly) { Write-Host 'Configured only (-ConfigureOnly).'; exit 0 }

# ---------------------------------------------------------------------------------------------------------------
# 6. Build
# ---------------------------------------------------------------------------------------------------------------
# All targets in one call: they compile the product's sources each for itself, so Ninja can work on them side by side
Step "Build $($Target -join ', ') (--parallel $Parallel)"
& cmake --build $build --target @Target --parallel $Parallel
if ($LASTEXITCODE -ne 0) { Stop-Build "the build of $($Target -join ', ') failed" $LASTEXITCODE }

Step 'Products'
$artefacts = Join-Path $build "SONOVEIL_artefacts\$Config"
$products = @()
if (Test-Path -LiteralPath $artefacts) {
    $products += @(Get-ChildItem -LiteralPath $artefacts -Filter '*.exe' -File -Recurse)
    $products += @(Get-ChildItem -LiteralPath $artefacts -Filter '*.vst3' -Directory -Recurse)
}
$products | ForEach-Object { Write-Host "  $($_.FullName)" }
if ($Tests) {
    foreach ($name in 'sonoveil_tests', 'sonoveil_render') {
        $program = Join-Path $build "${name}_artefacts\$Config\$name.exe"
        if (Test-Path -LiteralPath $program) { Write-Host "  $program" }
    }
}
