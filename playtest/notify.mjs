import { spawn } from "node:child_process";
import { fileURLToPath } from "node:url";

const cue = fileURLToPath(new URL("./notify.ps1", import.meta.url));

export function notify(message, type = "saved") {
  console.log("[playtest]", message);
  if (process.env.PLAYTEST_NOTIFICATIONS === "0") return;
  const command =
    process.platform === "win32" ? "powershell.exe" : "notify-send";
  const args =
    process.platform === "win32"
      ? [
          "-NoProfile",
          "-NonInteractive",
          "-ExecutionPolicy",
          "Bypass",
          "-File",
          cue,
          "-Kind",
          type,
        ]
      : ["-a", "Playtest Recorder", "Playtest Recorder", message];
  const child = spawn(command, args, { windowsHide: true, stdio: "ignore" });
  child.on("error", () => {});
  child.unref();
}
