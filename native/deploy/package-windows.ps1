param(
    [Parameter(Mandatory = $true)][string]$BuildDir,
    [Parameter(Mandatory = $true)][string]$SourceDir,
    [Parameter(Mandatory = $true)][string]$Destination,
    [string]$Windeployqt = ""
)

$ErrorActionPreference = "Stop"
if (Test-Path -LiteralPath $Destination) {
    Remove-Item -Recurse -Force -LiteralPath $Destination
}
$binDir = Join-Path $Destination "bin"
$shareDir = Join-Path $Destination "share/playtest-deck"
New-Item -ItemType Directory -Force -Path $binDir, $shareDir | Out-Null

$executables = @(
    (Join-Path $BuildDir "playtest-deck.exe"),
    (Join-Path $BuildDir "playtest-deck-cli.exe"),
    (Join-Path $BuildDir "playtest-deck-launcher.exe")
)
foreach ($executable in $executables) {
    if (-not (Test-Path -LiteralPath $executable)) {
        throw "Missing native executable: $executable"
    }
    Copy-Item -LiteralPath $executable -Destination $binDir
}
Copy-Item -LiteralPath (Join-Path $SourceDir "playtest/worker.py") -Destination $shareDir
Copy-Item -LiteralPath (Join-Path $SourceDir "playtest/requirements.txt") -Destination $shareDir
Copy-Item -LiteralPath (Join-Path $SourceDir "native/deploy/package-windows-readme.txt") -Destination $Destination
Copy-Item -LiteralPath (Join-Path $SourceDir "native/deploy/install-mirabox.ps1") -Destination $Destination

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
    $Windeployqt = Find-Windeployqt -BuildDir $BuildDir
}
if ($Windeployqt) {
    & $Windeployqt --no-translations --dir $binDir (Join-Path $binDir "playtest-deck.exe")
    if ($LASTEXITCODE -ne 0) {
        throw "windeployqt failed for playtest-deck.exe"
    }
    & $Windeployqt --no-translations --dir $binDir (Join-Path $binDir "playtest-deck-cli.exe")
    if ($LASTEXITCODE -ne 0) {
        throw "windeployqt failed for playtest-deck-cli.exe"
    }
} else {
    Write-Warning "windeployqt was not found; stage the matching Qt 6.8 runtime next to the executables."
}
Write-Output "Windows package staged at $Destination (portable/per-user; no system installation performed)."
