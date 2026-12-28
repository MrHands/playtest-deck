import { spawn } from "node:child_process";
import { createInterface } from "node:readline";
import { fileURLToPath } from "node:url";
import { randomUUID } from "node:crypto";

const worker = fileURLToPath(new URL("./worker.py", import.meta.url));

export class Transcriber {
  constructor(
    settings,
    { args, logger = console, timeoutMs = 30 * 60 * 1000 } = {},
  ) {
    this.settings = settings;
    this.args = args;
    this.logger = logger;
    this.timeoutMs = timeoutMs;
    this.inFlight = null;
    this.child = null;
  }

  start() {
    const s = this.settings;
    const child = spawn(
      s.python,
      this.args ?? [
        "-u",
        worker,
        "--model",
        s.model,
        "--device",
        s.device,
        "--compute-type",
        s.computeType,
        "--cpu-threads",
        String(s.cpuThreads),
        "--language",
        s.language,
      ],
      { windowsHide: true, stdio: ["pipe", "pipe", "pipe"] },
    );
    this.child = child;
    let stderr = "";
    child.stderr.on("data", (chunk) => {
      stderr = (stderr + chunk).slice(-3000);
    });
    const fail = (error) => {
      if (this.child !== child) return;
      this.child = null;
      if (this.inFlight) {
        const pending = this.inFlight;
        this.inFlight = null;
        clearTimeout(pending.timer);
        pending.reject(error);
      }
    };
    child.once("error", fail);
    child.stdin.on("error", (error) => {
      fail(error);
      child.kill();
    });
    child.once("close", (code) =>
      fail(new Error("Whisper worker exited (" + code + "): " + stderr)),
    );
    createInterface({ input: child.stdout }).on("line", (line) => {
      if (this.child !== child || !this.inFlight) return;
      let response;
      try {
        response = JSON.parse(line);
      } catch {
        return;
      }
      if (response.id !== this.inFlight.id) return;
      const pending = this.inFlight;
      this.inFlight = null;
      clearTimeout(pending.timer);
      if (response.error) pending.reject(new Error(response.error));
      else if (
        typeof response.text !== "string" ||
        !Array.isArray(response.segments)
      )
        pending.reject(new Error("Invalid transcription response"));
      else pending.resolve(response);
    });
  }

  transcribe(audio, prompt) {
    if (this.inFlight) throw new Error("Transcription worker is busy");
    if (!this.child) this.start();
    const id = randomUUID();
    const child = this.child;
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => {
        if (this.inFlight?.id === id) {
          this.inFlight = null;
          this.child = null;
          child.kill();
          reject(new Error("Transcription timed out"));
        }
      }, this.timeoutMs);
      this.inFlight = { id, resolve, reject, timer };
      child.stdin.write(JSON.stringify({ id, audio, prompt }) + "\n");
    });
  }

  close() {
    const child = this.child;
    this.child = null;
    if (this.inFlight) {
      clearTimeout(this.inFlight.timer);
      this.inFlight.reject(new Error("Transcription worker stopped"));
      this.inFlight = null;
    }
    child?.kill();
  }
}
