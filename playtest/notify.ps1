param([ValidateSet('start','stop','saved','error')][string]$Kind = 'saved')
switch ($Kind) {
    'start' { [System.Media.SystemSounds]::Asterisk.Play() }
    'stop' { [System.Media.SystemSounds]::Beep.Play() }
    'saved' { [System.Media.SystemSounds]::Asterisk.Play() }
    'error' { [System.Media.SystemSounds]::Exclamation.Play() }
}
Start-Sleep -Milliseconds 400
