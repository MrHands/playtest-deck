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
