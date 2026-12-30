$ErrorActionPreference = "Stop"

$scriptPath = Join-Path $PSScriptRoot "package-windows.ps1"
$root = Join-Path ([System.IO.Path]::GetTempPath()) ("playtest deck package test " + [Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $root | Out-Null

function Write-TextFile {
    param([string]$Path, [string]$Content)
    $parent = Split-Path -Parent $Path
    if ($parent) {
        New-Item -ItemType Directory -Force -Path $parent | Out-Null
    }
    [System.IO.File]::WriteAllText($Path, $Content, (New-Object System.Text.UTF8Encoding($false)))
}

function New-FakePackageTree {
    param([string]$Root)
    $source = Join-Path $Root "source tree"
    $build = Join-Path $Root "build tree\native"
    Write-TextFile (Join-Path $source "worker\worker.py") "print('worker')`n"
    Write-TextFile (Join-Path $source "worker\requirements.txt") "faster-whisper==1.2.1`n"
    Write-TextFile (Join-Path $source "native\deploy\model-manifest.json") "{`"format`":`"playtest-deck-model-manifest`",`"version`":1,`"models`":[]}`n"
    Write-TextFile (Join-Path $source "native\testsupport\fixtures\speech\transcription-check.wav") "wav"
    Write-TextFile (Join-Path $source "native\deploy\package-windows-readme.txt") "readme`n"
    Write-TextFile (Join-Path $source "native\deploy\install-mirabox.ps1") "# install`n"
    foreach ($exe in @("playtest-deck.exe", "playtest-deck-cli.exe", "playtest-deck-launcher.exe")) {
        Write-TextFile (Join-Path $build $exe) "stub"
    }
    Write-TextFile (Join-Path $build "playtest-deck-manifest.json") "{`n  `"product`": `"playtest-deck`",`n  `"version`": `"0.1.2`"`n}`n"
    $runtime = Join-Path $Root "build tree\worker-runtime"
    Write-TextFile (Join-Path $runtime "runtime.json") "{`n  `"format`": `"playtest-deck-worker-runtime`",`n  `"version`": `"test-runtime-1`"`n}`n"
    Write-TextFile (Join-Path $runtime "python.exe") "stub python"
    Write-TextFile (Join-Path $runtime "worker.py") "print('worker')`n"
    $stub = Join-Path $Root "tools with space\windeployqt.cmd"
    Write-TextFile $stub (@"
@echo off
setlocal enabledelayedexpansion
set "dir="
:next
if "%~1"=="" goto done
if /I "%~1"=="--dir" goto setdir
shift
goto next
:setdir
shift
set "dir=%~1"
shift
goto next
:done
if not "%dir%"=="" type nul > "%dir%\Qt6Core.dll"
exit /b 0
"@)
    return @{
        Source = $source
        Build = $build
        Stub = $stub
    }
}

function Invoke-Package {
    param(
        [string]$BuildDir,
        [string]$SourceDir,
        [string]$Destination,
        [string]$Version = "",
        [string]$Windeployqt = ""
    )
    $arguments = @(
        "-NoProfile",
        "-ExecutionPolicy",
        "Bypass",
        "-File",
        $scriptPath,
        "-BuildDir",
        $BuildDir,
        "-SourceDir",
        $SourceDir,
        "-Destination",
        $Destination,
        "-Windeployqt",
        $Windeployqt
    )
    if ($Version) {
        $arguments += @("-Version", $Version)
    }
    $previousPreference = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    try {
        $output = & powershell @arguments 2>&1
        $code = $LASTEXITCODE
    } finally {
        $ErrorActionPreference = $previousPreference
    }
    return @{
        Code = $code
        Output = ($output | Out-String)
    }
}

$failures = New-Object System.Collections.Generic.List[string]
function Assert-True {
    param([bool]$Condition, [string]$Message)
    if (-not $Condition) {
        $failures.Add($Message)
        Write-Output ("FAIL: " + $Message)
    } else {
        Write-Output ("PASS: " + $Message)
    }
}

try {
    $tree = New-FakePackageTree -Root $root
    $destination = Join-Path $root "destination with spaces\package"
    $staging = Join-Path (Split-Path -Parent $tree.Build) "package\.staging"

    $first = Invoke-Package -BuildDir $tree.Build -SourceDir $tree.Source -Destination $destination -Windeployqt $tree.Stub
    Assert-True ($first.Code -eq 0) ("clean package succeeds without package.json: " + $first.Output)
    Assert-True (Test-Path -LiteralPath (Join-Path $destination ".playtest-deck-package") -PathType Leaf) "package marker written"
    Assert-True (Test-Path -LiteralPath (Join-Path $destination "bin\Qt6Core.dll") -PathType Leaf) "Qt runtime staged"
    Assert-True (Test-Path -LiteralPath (Join-Path $destination "share\playtest-deck\worker.py") -PathType Leaf) "worker asset staged"
    Assert-True (Test-Path -LiteralPath (Join-Path $destination "share\playtest-deck\worker-runtime\runtime.json") -PathType Leaf) "private worker runtime staged"
    Assert-True (Test-Path -LiteralPath (Join-Path $destination "share\playtest-deck\model-manifest.json") -PathType Leaf) "model manifest staged"
    Assert-True (Test-Path -LiteralPath (Join-Path $destination "share\playtest-deck\fixtures\speech\transcription-check.wav") -PathType Leaf) "speech fixture staged"
    $manifest = Get-Content -LiteralPath (Join-Path $destination "share\playtest-deck\manifest.json") -Raw | ConvertFrom-Json
    Assert-True ([string]$manifest.version -eq "0.1.2") "package manifest uses native version"
    Assert-True ([string]$manifest.workerRuntimeVersion -eq "test-runtime-1") "package manifest records worker runtime version"
    $remaining = @(Get-ChildItem -LiteralPath $staging -ErrorAction SilentlyContinue)
    Assert-True ($remaining.Count -eq 0) "staging directory cleaned after success"

    $second = Invoke-Package -BuildDir $tree.Build -SourceDir $tree.Source -Destination $destination -Windeployqt $tree.Stub
    Assert-True ($second.Code -eq 0) ("owned destination can be replaced: " + $second.Output)

    $unrelated = Join-Path $root "unrelated"
    New-Item -ItemType Directory -Force -Path $unrelated | Out-Null
    Write-TextFile (Join-Path $unrelated "keep.txt") "keep me"
    $unrelatedRun = Invoke-Package -BuildDir $tree.Build -SourceDir $tree.Source -Destination $unrelated -Windeployqt $tree.Stub
    Assert-True ($unrelatedRun.Code -ne 0) "unowned destination is refused"
    Assert-True (Test-Path -LiteralPath (Join-Path $unrelated "keep.txt") -PathType Leaf) "unowned sentinel preserved"
    Assert-True ((Test-Path -LiteralPath (Join-Path $unrelated ".playtest-deck-package")) -eq $false) "unowned destination not populated"

    Write-TextFile (Join-Path $destination "keep-owned.txt") "preserve on failure"
    $missingBuild = Join-Path $root "missing build\native"
    $missingSource = Join-Path $root "missing source"
    $missingTree = New-FakePackageTree -Root (Join-Path $root "missing tree")
    Remove-Item -LiteralPath (Join-Path $missingTree.Build "playtest-deck-cli.exe")
    $missingRun = Invoke-Package -BuildDir $missingTree.Build -SourceDir $missingTree.Source -Destination $destination -Windeployqt $missingTree.Stub
    Assert-True ($missingRun.Code -ne 0) "missing executable is refused"
    Assert-True (Test-Path -LiteralPath (Join-Path $destination "keep-owned.txt") -PathType Leaf) "existing output preserved on missing input failure"

    $badVersion = Invoke-Package -BuildDir $tree.Build -SourceDir $tree.Source -Destination $destination -Version "1.two.3" -Windeployqt $tree.Stub
    Assert-True ($badVersion.Code -ne 0) "invalid version is refused"
    $shortVersion = Invoke-Package -BuildDir $tree.Build -SourceDir $tree.Source -Destination $destination -Version "1.2" -Windeployqt $tree.Stub
    Assert-True ($shortVersion.Code -ne 0) "short version is refused"
    Assert-True (Test-Path -LiteralPath (Join-Path $destination "keep-owned.txt") -PathType Leaf) "existing output preserved on invalid version"

    $sourceRootRun = Invoke-Package -BuildDir $tree.Build -SourceDir $tree.Source -Destination $tree.Source -Windeployqt $tree.Stub
    Assert-True ($sourceRootRun.Code -ne 0) "source root destination is refused"
    Assert-True (Test-Path -LiteralPath (Join-Path $tree.Source "worker\worker.py") -PathType Leaf) "source tree preserved"
    $legacyFiles = @(Get-ChildItem -LiteralPath $destination -Recurse -File -Force | Where-Object {
        $_.Name -in @("index.html", "deck.js", "deck.css", "token.json", "notify.ps1", "screenshot.ps1", "server.mjs", "action.mjs") -or
        $_.DirectoryName -match '[\\/]web([\\/]|$)'
    })
    Assert-True ($legacyFiles.Count -eq 0) "staged package contains no legacy web, token, HTTP server or script files"
    $sourceHits = @(Get-ChildItem -LiteralPath (Join-Path $tree.Source "native") -Recurse -File -Include *.cpp, *.hpp -ErrorAction SilentlyContinue | Select-String -Pattern 'QTcpServer|QHttpServer|QHostAddress|PLAYTEST_TOKEN|Bearer ' -ErrorAction SilentlyContinue)
    Assert-True ($sourceHits.Count -eq 0) "native source contains no HTTP listener or token authentication"

    $noManifestTree = New-FakePackageTree -Root (Join-Path $root "no manifest tree")
    Remove-Item -LiteralPath (Join-Path $noManifestTree.Build "playtest-deck-manifest.json")
    $noManifest = Invoke-Package -BuildDir $noManifestTree.Build -SourceDir $noManifestTree.Source -Destination (Join-Path $root "no manifest dest") -Windeployqt $noManifestTree.Stub
    Assert-True ($noManifest.Code -ne 0) "missing native manifest is refused"

    $explicitVersion = Invoke-Package -BuildDir $noManifestTree.Build -SourceDir $noManifestTree.Source -Destination (Join-Path $root "explicit version dest") -Version "0.9.4" -Windeployqt $noManifestTree.Stub
    Assert-True ($explicitVersion.Code -eq 0) ("explicit version packages without manifest: " + $explicitVersion.Output)
    $explicitManifest = Get-Content -LiteralPath (Join-Path $root "explicit version dest\share\playtest-deck\manifest.json") -Raw | ConvertFrom-Json
    Assert-True ([string]$explicitManifest.version -eq "0.9.4") "explicit version written to package manifest"
} finally {
    if (Test-Path -LiteralPath $root) {
        Remove-Item -Recurse -Force -LiteralPath $root -ErrorAction SilentlyContinue
    }
}

if ($failures.Count -gt 0) {
    Write-Error ("Package script tests failed: " + $failures.Count)
    exit 1
}
Write-Output "All Windows package script checks passed."
exit 0
