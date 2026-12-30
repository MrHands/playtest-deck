param(
    [Parameter(Mandatory = $true)][string]$Destination,
    [Parameter(Mandatory = $true)][string]$SourceDir,
    [string]$HostPython = "",
    [string]$PythonVersion = "3.12.7",
    [string]$PythonUrl = "https://www.python.org/ftp/python/3.12.7/python-3.12.7-embed-amd64.zip",
    [string]$PythonSha256 = "0d57bb6cb078b74d23dbfe91f77d6780d45bed328911609f1f7ee2ba1606bf44",
    [string]$Requirements = "",
    [string]$WorkerScript = ""
)

$ErrorActionPreference = "Stop"

if (-not (Test-Path -LiteralPath $SourceDir -PathType Container)) {
    throw "Source directory not found: $SourceDir"
}
$sourceDirResolved = (Resolve-Path -LiteralPath $SourceDir).Path
if (-not $Requirements) {
    $Requirements = Join-Path $sourceDirResolved "playtest/requirements.txt"
}
if (-not $WorkerScript) {
    $WorkerScript = Join-Path $sourceDirResolved "playtest/worker.py"
}
foreach ($required in @($Requirements, $WorkerScript)) {
    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) {
        throw "Missing worker runtime input: $required"
    }
}
if (-not $HostPython) {
    $command = Get-Command "python" -ErrorAction SilentlyContinue
    if ($null -eq $command) {
        $command = Get-Command "python3" -ErrorAction SilentlyContinue
    }
    if ($null -eq $command) {
        throw "Host Python is required to install pinned wheels into the private runtime. Pass -HostPython."
    }
    $HostPython = $command.Source
}
if (-not (Test-Path -LiteralPath $HostPython -PathType Leaf)) {
    throw "Host Python not found: $HostPython"
}

$destinationFull = [System.IO.Path]::GetFullPath($Destination)
$destinationParent = Split-Path -Parent $destinationFull
if (-not $destinationParent) {
    throw "Destination needs a parent directory: $Destination"
}
if (Test-Path -LiteralPath $destinationFull) {
    if (-not (Test-Path -LiteralPath $destinationFull -PathType Container)) {
        throw "Destination is not a directory: $destinationFull"
    }
    $existing = @(Get-ChildItem -LiteralPath $destinationFull -Force)
    if ($existing.Count -gt 0 -and
        -not (Test-Path -LiteralPath (Join-Path $destinationFull "runtime.json") -PathType Leaf)) {
        throw "Refusing to replace an unrelated worker runtime destination: $destinationFull"
    }
}
New-Item -ItemType Directory -Force -Path $destinationParent | Out-Null
$stage = Join-Path $destinationParent (".worker-runtime-stage-" + [Guid]::NewGuid().ToString("N"))
$downloadDir = Join-Path $destinationParent (".worker-runtime-download-" + [Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $stage, $downloadDir | Out-Null

try {
    $zipPath = Join-Path $downloadDir "python-embed.zip"
    Write-Output "Downloading pinned Python $PythonVersion embeddable runtime..."
    Invoke-WebRequest -UseBasicParsing -Uri $PythonUrl -OutFile $zipPath -TimeoutSec 300
    $actualHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $zipPath).Hash.ToLowerInvariant()
    if ($actualHash -ne $PythonSha256.ToLowerInvariant()) {
        throw "Python embeddable checksum mismatch: expected $PythonSha256, got $actualHash"
    }
    Expand-Archive -LiteralPath $zipPath -DestinationPath $stage -Force

    $pthFiles = @(Get-ChildItem -LiteralPath $stage -Filter "python*._pth")
    if ($pthFiles.Count -ne 1) {
        throw "Expected one python*._pth file in the embeddable runtime, found $($pthFiles.Count)"
    }
    $pthPath = $pthFiles[0].FullName
    $pthLines = @(Get-Content -LiteralPath $pthPath -Encoding ASCII)
    if (-not ($pthLines -match '^\s*Lib\\site-packages\s*$')) {
        $pthLines += "Lib\site-packages"
    }
    if (-not ($pthLines -match '^\s*import site\s*$')) {
        $pthLines = @($pthLines | ForEach-Object { $_ -replace '^\s*#\s*import site\s*$', 'import site' })
        if (-not ($pthLines -match '^\s*import site\s*$')) {
            $pthLines += "import site"
        }
    }
    [System.IO.File]::WriteAllLines($pthPath, [string[]]$pthLines, (New-Object System.Text.UTF8Encoding($false)))
    $pythonExe = Join-Path $stage "python.exe"
    if (-not (Test-Path -LiteralPath $pythonExe -PathType Leaf)) {
        throw "Extracted Python embeddable runtime has no python.exe"
    }

    $sitePackages = Join-Path $stage "Lib\site-packages"
    New-Item -ItemType Directory -Force -Path $sitePackages | Out-Null
    Write-Output "Installing pinned worker wheels into the private runtime..."
    & $HostPython -m pip install --disable-pip-version-check --no-cache-dir --only-binary=:all: `
        --platform win_amd64 --python-version 3.12 --implementation cp --abi cp312 `
        --target $sitePackages -r $Requirements
    if ($LASTEXITCODE -ne 0) {
        throw "pip install into the private worker runtime failed with exit code $LASTEXITCODE"
    }

    Copy-Item -LiteralPath $WorkerScript -Destination (Join-Path $stage "worker.py")
    Copy-Item -LiteralPath $Requirements -Destination (Join-Path $stage "requirements.txt")
    $requirementsHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $Requirements).Hash.ToLowerInvariant()
    $workerHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $WorkerScript).Hash.ToLowerInvariant()
    $runtimeVersion = "1-python$PythonVersion"
    $runtimeManifest = [ordered]@{
        format = "playtest-deck-worker-runtime"
        version = $runtimeVersion
        pythonVersion = $PythonVersion
        requirementsSha256 = $requirementsHash
        workerSha256 = $workerHash
        builtAtUtc = [DateTime]::UtcNow.ToString("yyyy-MM-ddTHH:mm:ssZ")
    } | ConvertTo-Json
    [System.IO.File]::WriteAllText(
        (Join-Path $stage "runtime.json"),
        $runtimeManifest + [Environment]::NewLine,
        (New-Object System.Text.UTF8Encoding($false))
    )

    $probeDir = Join-Path $downloadDir "relocated working directory"
    New-Item -ItemType Directory -Force -Path $probeDir | Out-Null
    Push-Location $probeDir
    try {
        $probeOutput = & $pythonExe (Join-Path $stage "worker.py") --mode runtime 2>&1
        $probeCode = $LASTEXITCODE
    } finally {
        Pop-Location
    }
    if ($probeCode -ne 0) {
        throw "Private worker runtime failed runtime probe after relocation: $($probeOutput -join ' ')"
    }
    $probeText = ($probeOutput | Out-String)
    if ($probeText -notmatch '"ok":\s*true') {
        throw "Private worker runtime probe did not return ok=true: $probeText"
    }

    $previous = $null
    if (Test-Path -LiteralPath $destinationFull) {
        $previous = Join-Path $destinationParent (".worker-runtime-previous-" + [Guid]::NewGuid().ToString("N"))
        Move-Item -LiteralPath $destinationFull -Destination $previous
    }
    try {
        Move-Item -LiteralPath $stage -Destination $destinationFull
        $stage = ""
    } catch {
        if ($previous -and (Test-Path -LiteralPath $previous)) {
            if (Test-Path -LiteralPath $destinationFull) {
                Remove-Item -Recurse -Force -LiteralPath $destinationFull -ErrorAction SilentlyContinue
            }
            Move-Item -LiteralPath $previous -Destination $destinationFull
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
    if (Test-Path -LiteralPath $downloadDir) {
        Remove-Item -Recurse -Force -LiteralPath $downloadDir -ErrorAction SilentlyContinue
    }
}
Write-Output ("Private worker runtime staged at $destinationFull (version $runtimeVersion, Python $PythonVersion).")
