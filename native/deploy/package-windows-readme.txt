Playtest Deck portable/per-user package
=======================================

Run bin\playtest-deck.exe (tray-resident, use --tray to begin in the tray).
The CLI is bin\playtest-deck-cli.exe; launchers can share its command line.
The retained transcription worker is share\playtest-deck\worker.py with
requirements.txt; set up the Python environment explicitly (see Diagnostics
in the app). No login startup is enabled by this folder; opt in from
Diagnostics and disable the legacy recorder first. Data lives in the current
user's standard application data directory, separate from any installation
folder.

MiraBox setup: install and launch StreamDock, connect the MiraBox, configure
projects in Playtest Deck, then run:
  powershell -NoProfile -ExecutionPolicy Bypass -File install-mirabox.ps1
This installs/updates the "Playtest Deck" StreamDock profile for the connected
device and makes it active. Pass -Project <id> when Playtest Deck has multiple
projects, or -NoActivate to install without changing the active profile.
