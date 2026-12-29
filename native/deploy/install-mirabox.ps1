param(
    [string]$Launcher = "",
    [string]$Config = "",
    [string]$Project = "",
    [string]$StreamDockRoot = "",
    [string]$ProfileName = "Playtest Deck",
    [string]$ProfileId = "PL4YTEST-DECK-0001-N4T1-VE0000000001.sdProfile",
    [switch]$NoActivate,
    [switch]$NoRestart
)

$ErrorActionPreference = "Stop"

function Find-Launcher {
    param([string]$Value)
    if ($Value) {
        if (-not (Test-Path -LiteralPath $Value)) {
            throw "Launcher not found: $Value"
        }
        return (Resolve-Path -LiteralPath $Value).Path
    }
    $candidates = @(
        (Join-Path $PSScriptRoot "bin\playtest-deck-launcher.exe"),
        (Join-Path $PSScriptRoot "..\bin\playtest-deck-launcher.exe")
    )
    if ($env:LOCALAPPDATA) {
        $candidates += (Join-Path $env:LOCALAPPDATA "Programs\Playtest Deck\bin\playtest-deck-launcher.exe")
    }
    $candidates += @(
        (Join-Path $PSScriptRoot "..\..\solution\package\windows\bin\playtest-deck-launcher.exe"),
        (Join-Path $PSScriptRoot "..\..\build\package\windows\bin\playtest-deck-launcher.exe")
    )
    foreach ($candidate in $candidates) {
        if ($candidate -and (Test-Path -LiteralPath $candidate)) {
            return (Resolve-Path -LiteralPath $candidate).Path
        }
    }
    throw "Cannot find playtest-deck-launcher.exe. Pass -Launcher <path> or install the package first."
}

function Resolve-Project {
    param([string]$Requested, [string]$ConfigPath)
    $configPathToRead = $ConfigPath
    if (-not $configPathToRead) {
        if (-not $env:APPDATA) {
            $configPathToRead = ""
        } else {
            $configPathToRead = Join-Path $env:APPDATA "PlaytestDeck\PlaytestDeck\config.json"
        }
    } elseif (-not (Test-Path -LiteralPath $configPathToRead)) {
        throw "Configuration file not found: $configPathToRead"
    }
    $projects = @()
    if ($configPathToRead -and (Test-Path -LiteralPath $configPathToRead)) {
        try {
            $json = Get-Content -LiteralPath $configPathToRead -Raw -Encoding UTF8 | ConvertFrom-Json
            if ($null -ne $json.projects) {
                $projects = @($json.projects.PSObject.Properties.Name)
            }
        } catch {
            if (-not $Requested) {
                throw "Cannot read configuration ${configPathToRead}: $($_.Exception.Message)"
            }
            Write-Warning "Cannot read ${configPathToRead}; using -Project $Requested."
        }
    }
    $selected = $Requested
    if (-not $selected) {
        if ($projects.Count -gt 0) {
            $selected = $projects[0]
            Write-Host "Using configured project '$selected' from $configPathToRead."
        } else {
            $selected = "demo"
            Write-Host "No configured projects found; using 'demo'. Re-run with -Project <id> after configuring projects."
        }
    } elseif ($projects.Count -gt 0 -and $projects -notcontains $selected) {
        Write-Warning "Project '$selected' is not present in $configPathToRead; the Start key will invoke 'start $selected'."
    }
    if ($selected -notmatch '^[A-Za-z0-9._-]+$') {
        throw "Invalid project id '$selected'. Use only letters, digits, dots, underscores and hyphens."
    }
    return $selected
}

function Read-StreamDockSections {
    param([string[]]$Lines)
    $sections = [ordered]@{}
    $current = ""
    foreach ($line in $Lines) {
        if ($line -match '^\s*\[(.+?)\]\s*$') {
            $current = $Matches[1]
            if (-not $sections.Contains($current)) {
                $sections[$current] = New-Object System.Collections.ArrayList
            }
            continue
        }
        if ($current) {
            [void]$sections[$current].Add($line)
        }
    }
    return $sections
}

function Get-SectionValue {
    param($SectionLines, [string]$Key)
    foreach ($line in $SectionLines) {
        $index = $line.IndexOf("=")
        if ($index -gt 0 -and $line.Substring(0, $index).Trim() -eq $Key) {
            return $line.Substring($index + 1).Trim()
        }
    }
    return ""
}

function Read-DeviceIdentity {
    param([string]$Root)
    $configPath = Join-Path $Root "config\StreamDockConfig.ini"
    if (-not (Test-Path -LiteralPath $configPath)) {
        throw "StreamDock configuration not found at $configPath. Install and launch StreamDock, connect the MiraBox, then retry."
    }
    $lines = Get-Content -LiteralPath $configPath -Encoding UTF8
    $sections = Read-StreamDockSections -Lines $lines
    $currentLines = $sections["StreamDockCurrentDevice"]
    if ($null -eq $currentLines) {
        throw "No current StreamDock device in $configPath. Connect the MiraBox, launch StreamDock, then retry."
    }
    $deviceUuid = Get-SectionValue -SectionLines $currentLines -Key "Device"
    if (-not $deviceUuid) {
        throw "No current StreamDock device in $configPath. Connect the MiraBox, launch StreamDock, then retry."
    }
    $serial = Get-SectionValue -SectionLines $currentLines -Key ($deviceUuid + "\SerialNumber")
    $deviceSectionName = ""
    $activeProfileName = ""
    foreach ($name in $sections.Keys) {
        $sectionLines = $sections[$name]
        if ((Get-SectionValue -SectionLines $sectionLines -Key "DeviceUUID") -eq $deviceUuid) {
            $candidateName = Get-SectionValue -SectionLines $sectionLines -Key "sdProfileName"
            if ($candidateName) {
                $deviceSectionName = $name
                $activeProfileName = $candidateName
                break
            }
        }
    }
    $deviceModel = ""
    $profilesDir = Join-Path $Root "profiles"
    if ($activeProfileName) {
        $manifestPath = Join-Path (Join-Path $profilesDir $activeProfileName) "manifest.json"
        if (Test-Path -LiteralPath $manifestPath) {
            try {
                $manifest = Get-Content -LiteralPath $manifestPath -Raw -Encoding UTF8 | ConvertFrom-Json
                $deviceModel = [string]$manifest.DeviceModel
                if (-not $serial) {
                    $serial = [string]$manifest.DeviceSerialNumber
                }
            } catch {
                Write-Warning "Cannot read existing StreamDock profile ${manifestPath}: $($_.Exception.Message)"
            }
        }
    }
    if (-not $deviceModel -and (Test-Path -LiteralPath $profilesDir)) {
        foreach ($dir in Get-ChildItem -LiteralPath $profilesDir -Directory) {
            $manifestPath = Join-Path $dir.FullName "manifest.json"
            if (-not (Test-Path -LiteralPath $manifestPath)) {
                continue
            }
            try {
                $manifest = Get-Content -LiteralPath $manifestPath -Raw -Encoding UTF8 | ConvertFrom-Json
                if ([string]$manifest.DeviceUUID -eq $deviceUuid) {
                    $deviceModel = [string]$manifest.DeviceModel
                    if (-not $serial) {
                        $serial = [string]$manifest.DeviceSerialNumber
                    }
                    if ($deviceModel) {
                        break
                    }
                }
            } catch {
            }
        }
    }
    if (-not $deviceModel) {
        throw "Cannot determine the StreamDock device model for '$deviceUuid'. Connect the MiraBox, open StreamDock once, then retry."
    }
    if (-not $serial) {
        throw "Cannot determine the StreamDock device serial number for '$deviceUuid'."
    }
    return @{
        ConfigPath = $configPath
        DeviceSectionName = $deviceSectionName
        DeviceUuid = $deviceUuid
        DeviceModel = $deviceModel
        SerialNumber = $serial
        ActiveProfileName = $activeProfileName
    }
}

function New-MiraBoxIcon {
    param([string]$Path, [string]$Label, [string]$Color)
    $bitmap = New-Object System.Drawing.Bitmap 144, 144
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    $graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $graphics.Clear([System.Drawing.Color]::FromArgb(32, 34, 46))
    $brush = New-Object System.Drawing.SolidBrush([System.Drawing.ColorTranslator]::FromHtml($Color))
    $graphics.FillEllipse($brush, 14, 14, 116, 116)
    $fontSize = 20
    if ($Label.Length -gt 5) {
        $fontSize = 16
    }
    $font = New-Object System.Drawing.Font(
        "Segoe UI",
        $fontSize,
        [System.Drawing.FontStyle]::Bold,
        [System.Drawing.GraphicsUnit]::Pixel
    )
    $format = New-Object System.Drawing.StringFormat
    $format.Alignment = [System.Drawing.StringAlignment]::Center
    $format.LineAlignment = [System.Drawing.StringAlignment]::Center
    $rectangle = New-Object System.Drawing.RectangleF(0, 0, 144, 144)
    $graphics.DrawString($Label, $font, [System.Drawing.Brushes]::Black, $rectangle, $format)
    $graphics.Dispose()
    $bitmap.Save($Path, [System.Drawing.Imaging.ImageFormat]::Png)
    $bitmap.Dispose()
}

$launcherPath = Find-Launcher -Value $Launcher
$projectId = Resolve-Project -Requested $Project -ConfigPath $Config
if (-not $StreamDockRoot) {
    if (-not $env:APPDATA) {
        throw "APPDATA is not set; pass -StreamDockRoot."
    }
    $StreamDockRoot = Join-Path $env:APPDATA "HotSpot\StreamDock"
}
if (-not (Test-Path -LiteralPath $StreamDockRoot)) {
    throw "StreamDock app data not found at $StreamDockRoot. Install and launch StreamDock, connect the MiraBox, then retry."
}
$identity = Read-DeviceIdentity -Root $StreamDockRoot
$profilesDir = Join-Path $StreamDockRoot "profiles"
$profileDir = Join-Path $profilesDir $ProfileId
$configPath = $identity.ConfigPath

if (Test-Path -LiteralPath $profileDir) {
    try {
        Remove-Item -LiteralPath $profileDir -Recurse -Force
    } catch {
        throw "Cannot replace $profileDir. Close StreamDock and retry: $($_.Exception.Message)"
    }
}
New-Item -ItemType Directory -Force -Path (Join-Path $profileDir "Images"), (Join-Path $profileDir "profiles") | Out-Null

Add-Type -AssemblyName System.Drawing
$definitions = @(
    @{ Key = "0,2"; File = "start.png"; Label = "Start"; Title = "Start"; Arguments = "start $projectId"; Color = "#baff68" },
    @{ Key = "1,2"; File = "dictate.png"; Label = "Talk"; Title = "Talk"; Arguments = "dictate"; Color = "#ff839a" },
    @{ Key = "2,2"; File = "capture.png"; Label = "Shot"; Title = "Capture"; Arguments = "capture"; Color = "#69d9ff" },
    @{ Key = "3,2"; File = "end.png"; Label = "End"; Title = "End"; Arguments = "end-test"; Color = "#ffc174" },
    @{ Key = "4,2"; File = "report.png"; Label = "Report"; Title = "Report"; Arguments = "report"; Color = "#97acff" },
    @{ Key = "0,1"; File = "bug.png"; Label = "Bug"; Title = "Bug"; Arguments = "bug"; Color = "#ff9d6c" },
    @{ Key = "1,1"; File = "love.png"; Label = "Love"; Title = "Love"; Arguments = "love"; Color = "#ff7eb6" },
    @{ Key = "2,1"; File = "bookmark.png"; Label = "Mark"; Title = "Bookmark"; Arguments = "bookmark"; Color = "#b6a4ff" }
)
$actions = [ordered]@{}
foreach ($definition in $definitions) {
    $iconPath = Join-Path $profileDir ("Images\" + $definition.File)
    New-MiraBoxIcon -Path $iconPath -Label $definition.Label -Color $definition.Color
    $actions[$definition.Key] = [ordered]@{
        ActionID = [guid]::NewGuid().ToString()
        Controller = ""
        Name = "Open"
        Settings = [ordered]@{
            appArguments = $definition.Arguments
            openShowState = $false
            path = $launcherPath
        }
        State = 0
        States = @(
            @{
                Image = $definition.File
                Title = $definition.Title
            }
        )
        UUID = "com.hotspot.streamdock.system.open"
    }
}
$manifest = [ordered]@{
    Actions = $actions
    DeviceModel = $identity.DeviceModel
    DeviceSerialNumber = $identity.SerialNumber
    DeviceUUID = $identity.DeviceUuid
    Name = $ProfileName
    Pages = [ordered]@{
        Current = $ProfileId
        Pages = @($ProfileId)
    }
    Version = "1.0"
}
$manifestPath = Join-Path $profileDir "manifest.json"
$manifestJson = $manifest | ConvertTo-Json -Depth 10
[System.IO.File]::WriteAllText($manifestPath, $manifestJson, (New-Object System.Text.UTF8Encoding($false)))

$activated = $false
if (-not $NoActivate) {
    if (-not $identity.DeviceSectionName) {
        throw "Cannot activate startup for '$($identity.DeviceUuid)': no StreamDock device configuration section was found in $configPath."
    }
    $backupPath = Join-Path (Split-Path $configPath -Parent) "StreamDockConfig.before-playtest-deck.ini"
    if (-not (Test-Path -LiteralPath $backupPath)) {
        Copy-Item -LiteralPath $configPath -Destination $backupPath
    }
    $escapedProfilePath = $profileDir.Replace("\", "\\")
    $lineText = Get-Content -LiteralPath $configPath -Raw -Encoding UTF8
    $lines = $lineText -split "`r?`n"
    $outputLines = New-Object System.Collections.ArrayList
    $currentSection = ""
    $updatedName = $false
    $updatedPath = $false
    foreach ($line in $lines) {
        if ($line -match '^\s*\[(.+?)\]\s*$') {
            $currentSection = $Matches[1]
            [void]$outputLines.Add($line)
            continue
        }
        if ($currentSection -eq $identity.DeviceSectionName) {
            if ($line -match '^\s*sdProfileName=') {
                [void]$outputLines.Add("sdProfileName=$ProfileId")
                $updatedName = $true
                continue
            }
            if ($line -match '^\s*sdProfilePath=') {
                [void]$outputLines.Add("sdProfilePath=$escapedProfilePath")
                $updatedPath = $true
                continue
            }
        }
        [void]$outputLines.Add($line)
    }
    if (-not $updatedName -or -not $updatedPath) {
        throw "StreamDock device section '$($identity.DeviceSectionName)' in $configPath is missing sdProfileName or sdProfilePath."
    }
    [System.IO.File]::WriteAllText(
        $configPath,
        ($outputLines -join "`r`n"),
        (New-Object System.Text.UTF8Encoding($false))
    )
    $activated = $true

    $streamDockProcess = Get-Process "StreamDock" -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($null -ne $streamDockProcess) {
        if ($NoRestart) {
            Write-Host "StreamDock is running; restart it to load the updated Playtest Deck profile."
        } else {
            $streamDockPath = $streamDockProcess.Path
            Stop-Process -Id $streamDockProcess.Id -Force
            Start-Sleep -Milliseconds 500
            Start-Process -FilePath $streamDockPath
            Write-Host "Restarted StreamDock to load the Playtest Deck profile."
        }
    }
}

Write-Output "Installed StreamDock profile '$ProfileName' at $profileDir."
Write-Output "Project: $projectId"
Write-Output "Launcher: $launcherPath"
Write-Output "Top row: Start, Talk, Shot, End, Report. Bottom row: Bug, Love, Mark."
if ($activated) {
    Write-Output "Active profile updated for $($identity.DeviceUuid) (serial $($identity.SerialNumber))."
} else {
    Write-Output "Profile installed without changing the active StreamDock profile. Select '$ProfileName' in StreamDock."
}
