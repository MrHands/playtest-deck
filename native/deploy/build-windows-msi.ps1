param(
    [string]$SourceDir = "",
    [string]$BuildDir = "",
    [string]$PackageDir = "",
    [string]$DestinationDir = "",
    [string]$Version = "",
    [string]$WixExe = "",
    [string]$WixVersion = "5.0.2",
    [switch]$SkipPackage
)

$ErrorActionPreference = "Stop"

if (-not $SourceDir) {
    $SourceDir = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot "..\..")).Path
} else {
    $SourceDir = (Resolve-Path -LiteralPath $SourceDir).Path
}
if (-not $BuildDir) {
    $solutionBuild = Join-Path $SourceDir "solution\native"
    $fallbackBuild = Join-Path $SourceDir "build\native"
    if (Test-Path -LiteralPath (Join-Path $solutionBuild "playtest-deck.exe")) {
        $BuildDir = $solutionBuild
    } elseif (Test-Path -LiteralPath (Join-Path $fallbackBuild "playtest-deck.exe")) {
        $BuildDir = $fallbackBuild
    } else {
        throw "Cannot find playtest-deck.exe under solution/native or build/native. Configure and build first, or pass -BuildDir."
    }
}
if (-not (Test-Path -LiteralPath $BuildDir)) {
    throw "Build directory not found: $BuildDir"
}
$BuildDir = (Resolve-Path -LiteralPath $BuildDir).Path
$BuildRoot = Split-Path -Parent $BuildDir
if (-not $DestinationDir) {
    $DestinationDir = $BuildRoot
}
New-Item -ItemType Directory -Force -Path $DestinationDir | Out-Null
$DestinationDir = (Resolve-Path -LiteralPath $DestinationDir).Path
if (-not $PackageDir) {
    $PackageDir = Join-Path $BuildRoot "package\windows"
}

function Resolve-MsiVersion {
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
    $versionParts = $Requested.Split(".")
    if ($versionParts.Count -lt 3) {
        throw "MSI version must have at least three numeric parts: $Requested"
    }
    for ($index = 0; $index -lt 3; $index++) {
        if ($versionParts[$index] -notmatch '^\d+$') {
            throw "MSI version must start with three numeric parts: $Requested"
        }
    }
    $numeric = @(
        [int]$versionParts[0],
        [int]$versionParts[1],
        [int]$versionParts[2]
    )
    if ($numeric[0] -gt 255 -or $numeric[1] -gt 255 -or $numeric[2] -gt 65535) {
        throw "MSI version fields are out of range (major/minor <= 255, build <= 65535): $Requested"
    }
    return ($numeric -join ".")
}

$numericVersion = Resolve-MsiVersion -Requested $Version -BuildDir $BuildDir

if (-not $SkipPackage) {
    $packageScript = Join-Path $PSScriptRoot "package-windows.ps1"
    if (-not (Test-Path -LiteralPath $packageScript -PathType Leaf)) {
        throw "Packaging script not found: $packageScript"
    }
    & $packageScript -BuildDir $BuildDir -SourceDir $SourceDir -Destination $PackageDir -Version $numericVersion
}

$requiredFiles = @(
    (Join-Path $PackageDir "bin\playtest-deck.exe"),
    (Join-Path $PackageDir "bin\playtest-deck-cli.exe"),
    (Join-Path $PackageDir "bin\playtest-deck-launcher.exe"),
    (Join-Path $PackageDir "share\playtest-deck\worker.py"),
    (Join-Path $PackageDir "share\playtest-deck\requirements.txt"),
    (Join-Path $PackageDir "share\playtest-deck\manifest.json"),
    (Join-Path $PackageDir "share\playtest-deck\model-manifest.json"),
    (Join-Path $PackageDir "share\playtest-deck\fixtures\speech\transcription-check.wav"),
    (Join-Path $PackageDir "share\playtest-deck\worker-runtime\runtime.json"),
    (Join-Path $PackageDir "share\playtest-deck\worker-runtime\worker.py"),
    (Join-Path $PackageDir "share\playtest-deck\worker-runtime\python.exe"),
    (Join-Path $PackageDir "install-mirabox.ps1")
)
foreach ($required in $requiredFiles) {
    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) {
        throw "Staged package is incomplete; missing $required. Run package-windows (with windeployqt on PATH) first."
    }
}
$packageManifest = Get-Content -LiteralPath (Join-Path $PackageDir "share\playtest-deck\manifest.json") -Raw -Encoding UTF8 | ConvertFrom-Json
if ($null -eq $packageManifest -or [string]$packageManifest.version -ne $numericVersion) {
    throw "Staged package manifest version does not match the MSI version $numericVersion."
}
$qtRuntime = Get-ChildItem -LiteralPath (Join-Path $PackageDir "bin") -Filter "Qt6Core*.dll" -ErrorAction SilentlyContinue
if (-not $qtRuntime) {
    throw "Staged package has no Qt6Core runtime in $(Join-Path $PackageDir 'bin'). Run package-windows with the Qt 6.8.x bin directory on PATH (windeployqt) before building the MSI."
}

if (-not $WixExe) {
    $localWix = Join-Path $BuildRoot "tools\wix5\wix.exe"
    if (Test-Path -LiteralPath $localWix) {
        $WixExe = $localWix
    } else {
        $dotnet = Get-Command "dotnet" -ErrorAction SilentlyContinue
        if ($null -eq $dotnet) {
            throw "WiX $WixVersion is not installed at $localWix and dotnet is unavailable. Install .NET or pass -WixExe."
        }
        $toolsDir = Join-Path $BuildRoot "tools\wix5"
        New-Item -ItemType Directory -Force -Path $toolsDir | Out-Null
        & $dotnet.Source tool install --tool-path $toolsDir wix --version $WixVersion
        if ($LASTEXITCODE -ne 0) {
            throw "Failed to install WiX $WixVersion into $toolsDir."
        }
        $WixExe = Join-Path $toolsDir "wix.exe"
    }
}
if (-not (Test-Path -LiteralPath $WixExe)) {
    throw "WiX executable not found: $WixExe"
}

$msiDir = Join-Path $BuildRoot "msi"
New-Item -ItemType Directory -Force -Path $msiDir | Out-Null
$wxsPath = Join-Path $msiDir "PlaytestDeck.wxs"
$include = [System.Security.SecurityElement]::Escape((Join-Path $PackageDir "**"))
$productName = [System.Security.SecurityElement]::Escape("Playtest Deck")
$manufacturer = [System.Security.SecurityElement]::Escape("PlaytestDeck")
$wxs = @"
<?xml version="1.0" encoding="UTF-8"?>
<Wix xmlns="http://wixtoolset.org/schemas/v4/wxs">
  <Package
    Name="$productName"
    Manufacturer="$manufacturer"
    Version="$numericVersion"
    UpgradeCode="7E2E4D38-5B67-43F2-A7A0-6C9B9D40F421"
    Scope="perUser"
    InstallerVersion="500"
    Compressed="yes">
    <MajorUpgrade
      AllowSameVersionUpgrades="yes"
      DowngradeErrorMessage="A newer version of Playtest Deck is already installed." />
    <MediaTemplate EmbedCab="yes" />
    <StandardDirectory Id="LocalAppDataFolder">
      <Directory Id="ProgramsFolder" Name="Programs">
        <Directory Id="INSTALLFOLDER" Name="Playtest Deck">
          <Files Include="$include" />
        </Directory>
      </Directory>
    </StandardDirectory>
    <StandardDirectory Id="ProgramMenuFolder">
      <Directory Id="ApplicationProgramsFolder" Name="Playtest Deck">
        <Component Id="ApplicationShortcut" Guid="*">
          <Shortcut
            Id="PlaytestDeckShortcut"
            Name="Playtest Deck"
            Description="Playtest Deck"
            Target="[INSTALLFOLDER]bin\playtest-deck.exe"
            WorkingDirectory="INSTALLFOLDER" />
          <RemoveFolder Id="ApplicationProgramsFolder" On="uninstall" />
          <RegistryValue
            Root="HKCU"
            Key="Software\PlaytestDeck\PlaytestDeck"
            Name="ShortcutInstalled"
            Type="integer"
            Value="1"
            KeyPath="yes" />
        </Component>
      </Directory>
    </StandardDirectory>
  </Package>
</Wix>
"@
[System.IO.File]::WriteAllText($wxsPath, $wxs, (New-Object System.Text.UTF8Encoding($false)))

$msiPath = Join-Path $DestinationDir ("PlaytestDeck-" + $numericVersion + "-x64.msi")
Remove-Item -LiteralPath $msiPath -ErrorAction SilentlyContinue
& $WixExe build $wxsPath -arch x64 -o $msiPath
if ($LASTEXITCODE -ne 0) {
    throw "WiX build failed with exit code $LASTEXITCODE."
}
if (-not (Test-Path -LiteralPath $msiPath)) {
    throw "WiX build did not create $msiPath."
}
$msi = Get-Item -LiteralPath $msiPath
Write-Output ("Windows MSI installer created: " + $msi.FullName + " (" + $msi.Length + " bytes)")
