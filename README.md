# Playtest Deck

**Talk through your playtest. Take screenshots as you go. Finish with a Markdown report.**

You’ve just found a menu that’s impossible to read. Press **Record note**, say what’s wrong, and
take a screenshot. Change the resolution and take another. When you stop recording, both images
belong to the same observation. Take one more screenshot and it gets its own entry.

Playtest Deck runs in your system tray. Your screenshots, recordings and transcripts stay on your
computer. You can use it with a mouse, keyboard shortcuts or a MiraBox.

[Download for Windows and Linux](https://github.com/MrHands/playtest-deck/releases) ·
[Known issues](KNOWN-ISSUES.md) ·
[Report a problem](https://github.com/MrHands/playtest-deck/issues)

![Playtest Deck main window with capture controls, session log and session history](docs/images/main-window.png)

## Your first playtest

1. **Install Playtest Deck.** On Windows, run the MSI installer or open the portable package. On
   Linux, install the `PlaytestDeck-<version>-x86_64.flatpak` bundle from the releases page.
2. **Create your first project.** Give your game a name. If you use Git, select the repository
   folder to record which revision you tested. Change the project later with **Edit project…**
   beside the project selector; **Manage projects…** opens the full library with the current project
   selected.
3. **Choose an area and start a session.** Press **Set capture area…** beside **Draw & save**,
   choose the window or display, then drag a rectangle or use the whole window. The saved target
   appears beside the deck as, for example, `Firefox · 1920 × 1080 px · Full window`; **Clear area**
   makes the next screenshot ask again. Press **Start session** after setting the area before your
   first screenshot, or use **Change capture area…** during a session. A saved area is a setting for
   this project, not an active sharing connection.
4. **Capture a moment.** Try **Screenshot** for a quick snapshot or **Draw & save** to circle
   something first. You can start with screenshots and typed bug reports before setting up speech.
5. **End the session.** Let pending work finish, then choose **View report** to generate and preview
   your Markdown report.

## Choose what to capture

| Button                | What happens                                                                                                                            |
| --------------------- | --------------------------------------------------------------------------------------------------------------------------------------- |
| **Record note**       | Start a spoken observation. Press again to stop. You decide when to take screenshots.                                                   |
| **Record win**        | Record something that worked particularly well so you know what to keep.                                                                |
| **Screenshot**        | Add an image to the current recording, or save it separately when you’re not recording.                                                 |
| **Bookmark**          | Take a screenshot marked for follow-up.                                                                                                 |
| **Draw & save**       | Draw freehand on a screenshot before saving it.                                                                                         |
| **Report bug**        | Capture the game before the dialog opens. Mark up the image, type or dictate a comment, then save the bug or keep a draft.              |
| **Set capture area…** | Choose the source and source-pixel rectangle for screenshots before a session or between shots. **Clear area** resets the saved choice. |

The saved capture target is shown beside **Set capture area…** (which becomes **Change capture
area…**). Cancelling the preview keeps the previous target. **Edit project…** opens the displayed
project's label, vocabulary prompt, Git folder and **Edit every screenshot after capture** setting
without going through **Manage projects…**.

You can take another screenshot as soon as you stop recording. It gets its own entry even while the
previous note is still being transcribed.

## Set up dictation

Open **Settings → Microphone** to choose an input. If your recording is silent, try selecting your
microphone directly instead of using the system default.

Under **Settings → Local transcription**, download the speech model or import a copy you already
have. The Windows package includes everything else you need. Choose **Verify offline** to test
transcription with a short speech sample. After setup, you can work offline.

- **Want to keep playing?** Choose **Record for later transcription** when prompted.
- **Unusual character names?** Add them to the project’s vocabulary prompt under **Edit project…**
  (or **Manage projects…**).
- **Missing or damaged model files?** Use **Restore installation…** in Settings or Diagnostics to
  download and verify a replacement.

## Revisit a session

Open **Review sessions** to replay audio, correct a transcript, edit a screenshot or retry a failed
transcription. Removing a project from **Manage projects…** leaves its recordings and reports on
disk.

To share a playtest, choose **Open Folder** and keep `REPORT.md` together with its screenshots and
audio so the links work. The folder includes original recordings. Check its contents before sending
it to anyone.

## Use a MiraBox

Keep Playtest Deck running in the tray. On Windows, connect your MiraBox, launch StreamDock and
create a project in Playtest Deck first.

<details>
<summary>Install the ready-made StreamDock profile</summary>

Open PowerShell in the folder containing the included `install-mirabox.ps1` script and run

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\install-mirabox.ps1
```

By default, the script picks the first configured project, backs up the active profile
configuration, activates the Playtest Deck profile and restarts StreamDock if it’s running. Append
`-Project my-game` to choose a project by ID, or `-NoActivate -NoRestart` to switch profiles
yourself.

The top row has **Start**, **Talk**, **Shot**, **End** and **Report**. The second row has **Bug**,
**Love** and **Mark**.

</details>

<details>
<summary>Assign individual buttons yourself</summary>

Choose **Diagnostics → Generate MiraBox launchers**. Open the generated `buttons.tsv` and copy each
program and its arguments into a **Run program** key. Keep the display window option off so your
game stays focused. Regenerate the launchers after moving the app or changing projects.

</details>

## Coming from the browser version?

The desktop app replaces the old browser recorder. Stop the old recorder and disable its automatic
startup before importing. Keep a backup of your sessions.

Choose **Import existing configuration…** and select your old `playtest/config.json`. Earlier
sessions appear in **Review sessions** as read-only. New sessions go into a separate folder. Check
that you can open your old reports before removing the old installation, and update any MiraBox keys
that still launch the browser recorder.

## Platform support

Windows is the primary platform. A Linux Flatpak release is also available, but Linux builds are
experimental and screenshot capture on Wayland is currently disabled. See
[known issues](KNOWN-ISSUES.md) for limitations around display scaling, microphone disconnection and
desktop capture.

Found a problem? [Open an issue](https://github.com/MrHands/playtest-deck/issues) with your Playtest
Deck version, operating system and steps to reproduce it. Please leave private recordings and
screenshots out of public reports.

Building from source? See [developer instructions](AGENTS.md#build-and-test).
