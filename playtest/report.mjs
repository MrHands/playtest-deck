import { writeFile, rename } from "node:fs/promises";
import { join } from "node:path";
import { randomUUID } from "node:crypto";

export async function atomicWrite(file, text) {
  const pending = file + "." + randomUUID() + ".tmp";
  await writeFile(pending, text, { mode: 0o600 });
  await rename(pending, file);
}

const clean = (value) =>
  String(value ?? "")
    .replaceAll("&", "&amp;")
    .replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;");
const line = (value) => clean(value).replace(/[\r\n]/g, " ");
const kindLabel = {
  observation: "Observation",
  bug: "Bug",
  positive: "Positive finding",
  screenshot: "Screenshot",
  bookmark: "Bookmark",
};
const time = (value) => (value ? new Date(value).toLocaleString("sv-SE") : "—");

export function renderReport(session) {
  const out = [
    "# " + line(session.label) + " — Playtest " + session.id,
    "",
    "- Started: " + time(session.startedAt),
    "- Ended: " + time(session.endedAt),
    "- Status: " + session.status,
    "- Observations: " + session.observations.length,
    ...(session.git
      ? [
          "- Starting revision: `" +
            session.git.revision +
            "`" +
            (session.git.dirty ? " (working tree modified)" : ""),
        ]
      : []),
    "",
    "## Observations",
    "",
  ];
  for (const item of session.observations) {
    out.push(
      "### " + item.id + " — " + kindLabel[item.kind],
      "",
      "- Captured: " + time(item.capturedAt),
    );
    if (item.git)
      out.push(
        "- Revision: `" +
          item.git.revision +
          "`" +
          (item.git.dirty ? " (working tree modified)" : ""),
      );
    for (const shot of item.screenshots ?? (item.screenshot ? [item] : [])) {
      if (item.audio)
        out.push("", kindLabel[shot.kind] + " · " + time(shot.capturedAt));
      if (shot.screenshotStatus === "saved")
        out.push(
          "",
          "![" +
            kindLabel[shot.kind] +
            " " +
            item.id +
            "](" +
            shot.screenshot +
            ")",
        );
      else if (shot.screenshotStatus === "failed")
        out.push("", "Screenshot unavailable: " + line(shot.screenshotError));
      else if (shot.screenshotStatus === "pending")
        out.push("", "Screenshot pending.");
    }
    if (item.audio && item.recordingStatus === "saved")
      out.push("", "[Original audio](" + item.audio + ")");
    if (item.transcriptStatus === "saved") {
      out.push(
        "",
        "**Dictation (" + line(item.language || "unknown language") + ")**",
        "",
      );
      if (item.transcript.trim())
        out.push(
          ...clean(item.transcript)
            .split(/\r?\n/)
            .map((x) => "> " + x),
        );
      else out.push("No speech detected.");
    } else if (item.transcriptStatus === "failed") {
      out.push("", "Transcription failed: " + line(item.transcriptError));
    } else if (item.transcriptStatus !== "none")
      out.push("", "Transcription: " + item.transcriptStatus + ".");
    if (
      item.recordingStatus === "failed" ||
      item.recordingStatus === "interrupted"
    ) {
      out.push(
        "",
        "Recording " + item.recordingStatus + ": " + line(item.recordingError),
      );
      if (item.audioAvailable)
        out.push("[Potentially incomplete audio](" + item.audio + ")");
    }
    out.push("", "---", "");
  }
  return out.join("\n") + "\n";
}

export async function persist(session, directory) {
  await atomicWrite(
    join(directory, "session.json"),
    JSON.stringify(session, null, 2) + "\n",
  );
  await atomicWrite(
    join(directory, "observations.jsonl"),
    session.observations.map((x) => JSON.stringify(x)).join("\n") +
      (session.observations.length ? "\n" : ""),
  );
  await atomicWrite(join(directory, "REPORT.md"), renderReport(session));
}
