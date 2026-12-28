import { readFile } from "node:fs/promises";
import { resolve, dirname } from "node:path";
import { fileURLToPath } from "node:url";

export const root = fileURLToPath(new URL("../", import.meta.url));
export const validId = (value) =>
  typeof value === "string" && /^[a-z0-9][a-z0-9-]{0,62}$/.test(value);
export const kinds = [
  "observation",
  "bug",
  "positive",
  "screenshot",
  "bookmark",
];

export async function readSettings(
  file = resolve(root, "playtest/config.json"),
) {
  const c = JSON.parse(await readFile(file, "utf8"));
  const base = dirname(file);
  if (
    !c.projects ||
    typeof c.projects !== "object" ||
    Array.isArray(c.projects)
  )
    throw new Error("projects must be an object");
  for (const [id, project] of Object.entries(c.projects)) {
    if (
      !validId(id) ||
      typeof project.label !== "string" ||
      !project.label.trim()
    )
      throw new Error("Invalid project: " + id);
    if (project.repo && typeof project.repo !== "string")
      throw new Error("repo must be a path");
    if (project.repo) project.repo = resolve(base, project.repo);
  }
  const r = c.recording ?? {};
  const w = c.whisper ?? {};
  const maxSeconds = r.maxSeconds ?? 600;
  if (!Number.isInteger(maxSeconds) || maxSeconds < 1 || maxSeconds > 3600)
    throw new Error("maxSeconds must be 1–3600");
  const device = w.device ?? "cpu";
  if (!["cpu", "cuda"].includes(device))
    throw new Error("whisper.device must be cpu or cuda");
  const cpuThreads = w.cpuThreads ?? 4;
  if (!Number.isInteger(cpuThreads) || cpuThreads < 1 || cpuThreads > 128)
    throw new Error("Invalid CPU thread count");
  const linuxTool = c.screenshot?.linuxTool ?? "spectacle";
  if (!["spectacle", "grim", "gnome-screenshot", "none"].includes(linuxTool))
    throw new Error("Unsupported Linux screenshot tool");
  return {
    outputDir: resolve(base, c.outputDir ?? "../playtests"),
    projects: c.projects,
    recording: {
      ffmpeg: r.ffmpeg ?? "ffmpeg",
      windowsDevice: r.windowsDevice ?? "",
      linuxDevice: r.linuxDevice ?? "default",
      maxSeconds,
    },
    screenshot: { linuxTool },
    whisper: {
      python:
        w.python ||
        resolve(
          root,
          "playtest/.venv",
          process.platform === "win32" ? "Scripts/python.exe" : "bin/python",
        ),
      model: w.model ?? "small",
      device,
      computeType: w.computeType ?? "int8",
      language: w.language ?? "auto",
      cpuThreads,
    },
  };
}
