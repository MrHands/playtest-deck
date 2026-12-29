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

if (-not $Windeployqt) {
    $command = Get-Command "windeployqt" -ErrorAction SilentlyContinue
    if ($null -ne $command) {
        $Windeployqt = $command.Source
    }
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
