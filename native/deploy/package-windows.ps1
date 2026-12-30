param(
    [Parameter(Mandatory = $true)][string]$BuildDir,
    [Parameter(Mandatory = $true)][string]$SourceDir,
    [Parameter(Mandatory = $true)][string]$Destination,
    [string]$Version = "",
    [string]$Windeployqt = "",
    [string]$WorkerRuntimeDir = ""
)

$ErrorActionPreference = "Stop"

function Resolve-RequiredDirectory {
    param([string]$Path, [string]$Label)
    if (-not (Test-Path -LiteralPath $Path -PathType Container)) {
        throw "$Label not found: $Path"
    }
    return (Resolve-Path -LiteralPath $Path).Path
}

function Assert-NoRedirectedPath {
    param([string]$Path)
    $current = $Path
    while ($current) {
        $item = Get-Item -LiteralPath $current -Force -ErrorAction SilentlyContinue
        if ($null -ne $item -and (($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0)) {
            throw "Refusing redirected destination path: $Path"
        }
        $parent = Split-Path -Parent $current
        if (-not $parent -or $parent -eq $current) {
            break
        }
        $current = $parent
    }
}

function Move-DirectoryWithRetry {
    param([string]$Source, [string]$Destination)
    $lastError = $null
    for ($attempt = 0; $attempt -lt 12; $attempt++) {
        try {
            [System.IO.Directory]::Move($Source, $Destination)
            return
        } catch [System.IO.IOException] {
            $lastError = $_
            Start-Sleep -Milliseconds (150 * ($attempt + 1))
        }
    }
    throw $lastError
}

function Resolve-Version {
    param([string]$Requested, [string]$BuildDir)
    if (-not $Requested) {
        $manifestPath = Join-Path $BuildDir "playtest-deck-manifest.json"
        if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf)) {
            throw "Version not supplied and native manifest is missing: $manifestPath. Pass -Version or reconfigure the build."
        }
        $manifest = Get-Content -LiteralPath $manifestPath -Raw -Encoding UTF8 | ConvertFrom-Json
        if ($null -eq $manifest -or -not $manifest.version) {
            throw "Native manifest has no version: $manifestPath"
        }
        $Requested = [string]$manifest.version
    }
    $parts = $Requested.Split(".")
    if ($parts.Count -lt 3) {
        throw "Package version must have at least three numeric parts: $Requested"
    }
    for ($index = 0; $index -lt 3; $index++) {
        if ($parts[$index] -notmatch '^\d+$') {
            throw "Package version must start with three numeric parts: $Requested"
        }
    }
    return ($parts[0..2] -join ".")
}

$buildDirResolved = Resolve-RequiredDirectory -Path $BuildDir -Label "Build directory"
$sourceDirResolved = Resolve-RequiredDirectory -Path $SourceDir -Label "Source directory"
$buildRoot = Split-Path -Parent $buildDirResolved

$numericVersion = Resolve-Version -Requested $Version -BuildDir $buildDirResolved

$executables = @(
    (Join-Path $buildDirResolved "playtest-deck.exe"),
    (Join-Path $buildDirResolved "playtest-deck-cli.exe"),
    (Join-Path $buildDirResolved "playtest-deck-launcher.exe")
)
$assets = @(
    (Join-Path $sourceDirResolved "playtest/worker.py"),
    (Join-Path $sourceDirResolved "playtest/requirements.txt"),
    (Join-Path $sourceDirResolved "native/deploy/model-manifest.json"),
    (Join-Path $sourceDirResolved "native/deploy/package-windows-readme.txt"),
    (Join-Path $sourceDirResolved "native/deploy/install-mirabox.ps1"),
    (Join-Path $sourceDirResolved "native/testsupport/fixtures/speech/transcription-check.wav")
)
foreach ($required in ($executables + $assets)) {
    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) {
        throw "Missing required package input: $required"
    }
}

$runtimeCandidates = @()
if ($WorkerRuntimeDir) {
    $runtimeCandidates += $WorkerRuntimeDir
}
$runtimeCandidates += @(
    (Join-Path $buildRoot "worker-runtime"),
    (Join-Path $buildDirResolved "worker-runtime")
)
$runtimeRoot = ""
foreach ($candidate in $runtimeCandidates) {
    if ($candidate -and (Test-Path -LiteralPath $candidate -PathType Container) -and
        (Test-Path -LiteralPath (Join-Path $candidate "runtime.json") -PathType Leaf)) {
        $runtimeRoot = (Resolve-Path -LiteralPath $candidate).Path
        break
    }
}
if (-not $runtimeRoot) {
    throw "A private versioned worker runtime is required. Run native/deploy/stage-worker-runtime.ps1 -Destination <build tree>/worker-runtime -SourceDir <source> or pass -WorkerRuntimeDir."
}
$runtimePython = ""
foreach ($pythonCandidate in @("python.exe", "Scripts\python.exe")) {
    $candidatePath = Join-Path $runtimeRoot $pythonCandidate
    if (Test-Path -LiteralPath $candidatePath -PathType Leaf) {
        $runtimePython = $candidatePath
        break
    }
}
if (-not $runtimePython -or -not (Test-Path -LiteralPath (Join-Path $runtimeRoot "worker.py") -PathType Leaf)) {
    throw "Worker runtime is incomplete (missing python.exe or worker.py): $runtimeRoot"
}
$runtimeManifest = Get-Content -LiteralPath (Join-Path $runtimeRoot "runtime.json") -Raw -Encoding UTF8 | ConvertFrom-Json
if ($null -eq $runtimeManifest -or -not $runtimeManifest.version) {
    throw "Worker runtime manifest has no version: $runtimeRoot\runtime.json"
}
$runtimeVersion = [string]$runtimeManifest.version

function Find-Windeployqt {
    param([string]$BuildDir)
    $command = Get-Command "windeployqt" -ErrorAction SilentlyContinue
    if ($null -ne $command) {
        return $command.Source
    }
    $cachePaths = @(
        (Join-Path (Split-Path -Parent $BuildDir) "CMakeCache.txt"),
        (Join-Path $BuildDir "CMakeCache.txt")
    )
    foreach ($cachePath in $cachePaths) {
        if (-not (Test-Path -LiteralPath $cachePath)) {
            continue
        }
        $cache = @{}
        foreach ($line in Get-Content -LiteralPath $cachePath -Encoding UTF8) {
            if ($line -match '^([^:]+):[^=]*=(.*)$') {
                $cache[$Matches[1]] = $Matches[2].Trim()
            }
        }
        $roots = @()
        foreach ($key in @("Qt6CoreTools_DIR", "Qt6Core_DIR", "Qt6_DIR")) {
            if ($cache.ContainsKey($key) -and $cache[$key]) {
                try {
                    $roots += [System.IO.Path]::GetFullPath((Join-Path $cache[$key] "..\..\.."))
                } catch {
                }
            }
        }
        if ($cache.ContainsKey("CMAKE_PREFIX_PATH") -and $cache["CMAKE_PREFIX_PATH"]) {
            foreach ($prefix in $cache["CMAKE_PREFIX_PATH"].Split(";")) {
                if ($prefix.Trim()) {
                    $roots += $prefix.Trim()
                }
            }
        }
        foreach ($root in $roots) {
            $candidate = Join-Path $root "bin\windeployqt.exe"
            if (Test-Path -LiteralPath $candidate) {
                return (Resolve-Path -LiteralPath $candidate).Path
            }
        }
    }
    return ""
}

if (-not $Windeployqt) {
    $Windeployqt = Find-Windeployqt -BuildDir $buildDirResolved
}
if (-not $Windeployqt -or -not (Test-Path -LiteralPath $Windeployqt -PathType Leaf)) {
    throw "windeployqt is required to stage the Qt runtime. Pass -Windeployqt or configure with a Qt kit."
}

$destinationFull = [System.IO.Path]::GetFullPath($Destination)
if ($destinationFull -match '[\\/]$' -and $destinationFull.Length -gt 3) {
    $destinationFull = $destinationFull.TrimEnd('\', '/')
}
$sourceFull = $sourceDirResolved
$destinationComparison = $destinationFull.TrimEnd('\', '/')
$buildRootComparison = $buildRoot.TrimEnd('\', '/')
$buildDirComparison = $buildDirResolved.TrimEnd('\', '/')
if ($destinationComparison -eq $sourceFull.TrimEnd('\', '/') -or
    $destinationComparison -eq $buildRootComparison -or
    $destinationComparison -eq $buildDirComparison) {
    throw "Refusing to replace source or build root: $destinationFull"
}
if ($sourceFull.StartsWith($destinationComparison + [System.IO.Path]::DirectorySeparatorChar,
        [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Refusing to replace a directory that contains the source root: $destinationFull"
}
Assert-NoRedirectedPath -Path $destinationFull
if (Test-Path -LiteralPath $destinationFull) {
    if (-not (Test-Path -LiteralPath $destinationFull -PathType Container)) {
        throw "Destination is not a directory: $destinationFull"
    }
    if (-not (Test-Path -LiteralPath (Join-Path $destinationFull ".playtest-deck-package") -PathType Leaf)) {
        throw "Refusing to replace unowned destination (missing .playtest-deck-package): $destinationFull"
    }
}

$stagingRoot = Join-Path $buildRoot "package\.staging"
New-Item -ItemType Directory -Force -Path $stagingRoot | Out-Null
$stage = Join-Path $stagingRoot ("windows-" + [Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $stage | Out-Null
try {
    $binDir = Join-Path $stage "bin"
    $shareDir = Join-Path $stage "share/playtest-deck"
    New-Item -ItemType Directory -Force -Path $binDir, $shareDir | Out-Null
    foreach ($executable in $executables) {
        Copy-Item -LiteralPath $executable -Destination $binDir
    }
    Copy-Item -LiteralPath (Join-Path $sourceDirResolved "playtest/worker.py") -Destination $shareDir
    Copy-Item -LiteralPath (Join-Path $sourceDirResolved "playtest/requirements.txt") -Destination $shareDir
    Copy-Item -LiteralPath (Join-Path $sourceDirResolved "native/deploy/model-manifest.json") -Destination $shareDir
    $fixtureDir = Join-Path $shareDir "fixtures\speech"
    New-Item -ItemType Directory -Force -Path $fixtureDir | Out-Null
    Copy-Item -LiteralPath (Join-Path $sourceDirResolved "native/testsupport/fixtures/speech/transcription-check.wav") -Destination $fixtureDir
    Copy-Item -LiteralPath $runtimeRoot -Destination (Join-Path $shareDir "worker-runtime") -Recurse
    Copy-Item -LiteralPath (Join-Path $sourceDirResolved "native/deploy/package-windows-readme.txt") -Destination $stage
    Copy-Item -LiteralPath (Join-Path $sourceDirResolved "native/deploy/install-mirabox.ps1") -Destination $stage
    $manifestText = "{" + [Environment]::NewLine +
        "  `"product`": `"playtest-deck`"," + [Environment]::NewLine +
        "  `"version`": `"$numericVersion`"," + [Environment]::NewLine +
        "  `"workerRuntimeVersion`": `"$runtimeVersion`"" + [Environment]::NewLine +
        "}" + [Environment]::NewLine
    [System.IO.File]::WriteAllText(
        (Join-Path $shareDir "manifest.json"),
        $manifestText,
        (New-Object System.Text.UTF8Encoding($false))
    )
    [System.IO.File]::WriteAllText(
        (Join-Path $stage ".playtest-deck-package"),
        "format=playtest-deck-package`nproduct=playtest-deck`nversion=$numericVersion`n",
        (New-Object System.Text.UTF8Encoding($false))
    )
    & $Windeployqt --no-translations --dir $binDir (Join-Path $binDir "playtest-deck.exe")
    if ($LASTEXITCODE -ne 0) {
        throw "windeployqt failed for playtest-deck.exe"
    }
    & $Windeployqt --no-translations --dir $binDir (Join-Path $binDir "playtest-deck-cli.exe")
    if ($LASTEXITCODE -ne 0) {
        throw "windeployqt failed for playtest-deck-cli.exe"
    }
    $qtRuntime = Get-ChildItem -LiteralPath $binDir -Filter "Qt6Core*.dll" -ErrorAction SilentlyContinue
    if (-not $qtRuntime) {
        throw "windeployqt did not stage the Qt6Core runtime into $binDir"
    }

    $destinationParent = Split-Path -Parent $destinationFull
    if ($destinationParent) {
        New-Item -ItemType Directory -Force -Path $destinationParent | Out-Null
    }
    $previous = $null
    if (Test-Path -LiteralPath $destinationFull) {
        $previous = Join-Path $destinationParent (
            ".playtest-deck-previous-" + [Guid]::NewGuid().ToString("N")
        )
        Move-DirectoryWithRetry -Source $destinationFull -Destination $previous
    }
    try {
        Move-DirectoryWithRetry -Source $stage -Destination $destinationFull
        $stage = ""
    } catch {
        if ($previous -and (Test-Path -LiteralPath $previous)) {
            if (Test-Path -LiteralPath $destinationFull) {
                Remove-Item -Recurse -Force -LiteralPath $destinationFull -ErrorAction SilentlyContinue
            }
            Move-DirectoryWithRetry -Source $previous -Destination $destinationFull
        }
        throw
    }
    if ($previous) {
        Remove-Item -Recurse -Force -LiteralPath $previous -ErrorAction SilentlyContinue
    }
} finally {
    if ($stage -and (Test-Path -LiteralPath $stage)) {
        Remove-Item -Recurse -Force -LiteralPath $stage -ErrorAction SilentlyContinue
    }
}
Write-Output ("Windows package staged at " + $destinationFull + " (version " + $numericVersion + "; portable/per-user; no system installation performed).")
