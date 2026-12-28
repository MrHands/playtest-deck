import { spawn, execFile } from "node:child_process";
import { promisify } from "node:util";
import { stat } from "node:fs/promises";
import { fileURLToPath } from "node:url";

const execute = promisify(execFile);
const script = fileURLToPath(new URL("./screenshot.ps1", import.meta.url));
const fileExists = async (path, min = 0) =>
  (await stat(path).catch(() => null))?.size > min;

export function startRecording(settings, destination, inputOverride) {
  const { ffmpeg, windowsDevice, linuxDevice, maxSeconds } = settings;
  const input =
    inputOverride ??
    (process.platform === "win32"
      ? ["-f", "dshow", "-i", "audio=" + windowsDevice]
      : ["-f", "pulse", "-i", linuxDevice]);
  if (!inputOverride && process.platform === "win32" && !windowsDevice)
    throw new Error(
      "Set recording.windowsDevice in playtest/config.json first",
    );
  const child = spawn(
    ffmpeg,
    [
      "-hide_banner",
      "-loglevel",
      "error",
      "-nostats",
      "-y",
      ...input,
      "-t",
      String(maxSeconds),
      "-vn",
      "-ac",
      "1",
      "-ar",
      "16000",
      "-c:a",
      "pcm_s16le",
      destination,
    ],
    { windowsHide: true, stdio: ["pipe", "ignore", "pipe"] },
  );
  let stderr = "";
  let spawnError;
  let timer;
  child.stderr.on("data", (chunk) => {
    stderr = (stderr + chunk).slice(-2000);
  });
  child.stdin.on("error", () => {});
  const done = new Promise((resolve, reject) => {
    child.on("error", (error) => {
      spawnError = error;
    });
    child.once("close", async (code) => {
      clearTimeout(timer);
      if (spawnError) return reject(spawnError);
      if (code !== 0 || !(await fileExists(destination, 44)))
        return reject(
          new Error(stderr.trim() || "Recording produced no usable WAV file"),
        );
      resolve();
    });
  });
  let stopping = false;
  return {
    done,
    stop() {
      if (!stopping && child.exitCode === null && child.signalCode === null) {
        stopping = true;
        child.stdin.write("q\n");
        timer = setTimeout(() => child.kill("SIGKILL"), 5000);
        timer.unref();
      }
      return done;
    },
  };
}

export async function captureScreenshot(settings, destination) {
  if (process.platform === "win32") {
    await execute(
      "powershell.exe",
      [
        "-NoProfile",
        "-NonInteractive",
        "-ExecutionPolicy",
        "Bypass",
        "-File",
        script,
        "-Destination",
        destination,
      ],
      { windowsHide: true, timeout: 10000 },
    );
  } else {
    const tool = settings.linuxTool;
    if (tool === "none") throw new Error("Screenshot capture disabled");
    const args = {
      spectacle: ["-b", "-a", "-n", "-o", destination],
      grim: [destination],
      "gnome-screenshot": ["-w", "-f", destination],
    }[tool];
    await execute(tool, args, { timeout: 15000 });
  }
  if (!(await fileExists(destination, 8)))
    throw new Error("Screenshot tool did not produce an image");
}

export async function gitInfo(repo) {
  if (!repo) return null;
  try {
    const options = {
      cwd: repo,
      windowsHide: true,
      timeout: 2000,
      maxBuffer: 1024 * 1024,
    };
    const [head, status] = await Promise.all([
      execute("git", ["rev-parse", "HEAD"], options),
      execute("git", ["status", "--porcelain"], options),
    ]);
    return { revision: head.stdout.trim(), dirty: !!status.stdout.trim() };
  } catch {
    return null;
  }
}
