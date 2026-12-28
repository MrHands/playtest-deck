import test from "node:test";
import assert from "node:assert/strict";
import { mkdtemp, readFile, writeFile, mkdir, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { once } from "node:events";
import { fileURLToPath } from "node:url";
import { execFileSync } from "node:child_process";
import { setTimeout as sleep } from "node:timers/promises";
import { Recorder } from "../session.mjs";
import { createPlaytestServer } from "../server.mjs";
import { Transcriber } from "../transcriber.mjs";
import { startRecording } from "../media.mjs";

const TOKEN = "x".repeat(32);
const quiet = { error() {} };
const settingsFor = (outputDir) => ({
  outputDir,
  projects: {
    demo: { label: "Demo", prompt: "Nova" },
    other: { label: "Other" },
  },
  recording: { ffmpeg: "ffmpeg", maxSeconds: 30 },
  screenshot: {},
  whisper: {},
});
const screenshot = async (_settings, dest) =>
  writeFile(dest, Buffer.from("fake image bytes"));
const git = async () => ({ revision: "abc123", dirty: true });
function fakeRecord(_settings, dest) {
  let finish;
  const done = new Promise((resolve, reject) => {
    finish = () => writeFile(dest, Buffer.alloc(100)).then(resolve, reject);
  });
  return {
    done,
    stop: () => {
      finish();
      return done;
    },
  };
}
const fakeSpeech = {
  transcribe: async () => ({
    text: "Nova is sweet.\nRethink progression.",
    language: "en",
    segments: [],
  }),
};

async function temporary(t) {
  const folder = await mkdtemp(join(tmpdir(), "playtest-recorder-"));
  t.after(() => rm(folder, { recursive: true, force: true }));
  return folder;
}
async function listen(t, server) {
  server.listen(0, "127.0.0.1");
  await once(server, "listening");
  t.after(async () => {
    server.closeAllConnections();
    await new Promise((resolve) => server.close(resolve));
  });
  return "http://127.0.0.1:" + server.address().port;
}
async function create(t, options = {}) {
  const folder = await temporary(t);
  const recorder = new Recorder(settingsFor(folder), {
    record: fakeRecord,
    transcriber: fakeSpeech,
    screenshot,
    git,
    logger: quiet,
    ...options,
  });
  await recorder.initialize();
  const base = await listen(t, createPlaytestServer(recorder, TOKEN));
  t.after(() => recorder.shutdown());
  async function call(path, body, token = TOKEN) {
    const res = await fetch(base + path, {
      method: body === undefined ? "GET" : "POST",
      headers: {
        Authorization: "Bearer " + token,
        "Content-Type": "application/json",
      },
      ...(body === undefined ? {} : { body: JSON.stringify(body) }),
    });
    return { status: res.status, data: await res.json() };
  }
  return { recorder, base, call, folder };
}
test("real HTTP lifecycle captures classified notes, preserves order and finalizes report", async (t) => {
  const { recorder, call, folder } = await create(t);
  assert.equal(
    (await call("/api/session/start", { project: "../bad" })).status,
    400,
  );
  assert.equal((await call("/api/capture", {})).status, 409);
  assert.equal(
    (await call("/api/session/start", { project: "demo" }, "bad")).status,
    401,
  );
  const start = await call("/api/session/start", { project: "demo" });
  assert.equal(start.status, 202);
  assert.equal(
    (await call("/api/session/start", { project: "demo" })).status,
    409,
  );
  assert.equal(
    (await call("/api/recording/toggle", { kind: "bug" })).data.recording,
    true,
  );
  await call("/api/capture", {});
  assert.equal((await call("/api/capture", { kind: "bookmark" })).status, 202);
  assert.equal(
    (await call("/api/recording/toggle", { kind: "positive" })).data.recording,
    false,
  );
  await call("/api/capture", { kind: "bookmark" });
  await recorder.waitIdle();
  assert.equal(
    (await call("/api/recording/toggle", { kind: "positive" })).data.recording,
    true,
  );
  assert.equal((await call("/api/session/end", {})).status, 202);
  await recorder.waitIdle();
  const status = await call("/api/status");
  assert.equal(status.data.active, null);
  assert.equal(status.data.latest.status, "complete");
  assert.equal(status.data.latest.observations, 3);
  const dir = join(folder, "demo", start.data.id);
  const report = await readFile(join(dir, "REPORT.md"), "utf8");
  assert.match(report, /001 — Bug/);
  assert.match(report, /002 — Bookmark/);
  assert.match(report, /003 — Positive finding/);
  assert.match(report, /Nova is sweet/);
  assert.ok(report.includes("001-001.png"));
  assert.match(report, /audio\/003\.wav/);
  const records = (await readFile(join(dir, "observations.jsonl"), "utf8"))
    .trim()
    .split("\n")
    .map(JSON.parse);
  assert.deepEqual(
    records.map((x) => x.kind),
    ["bug", "bookmark", "positive"],
  );
  assert.equal(records[0].transcript, "Nova is sweet.\nRethink progression.");
  assert.deepEqual(
    records[0].screenshots.map((x) => x.kind),
    ["screenshot", "bookmark"],
  );
  assert.deepEqual(records[2].screenshots, []);
  assert.ok(report.includes("001-002.png"));
  assert.equal(records[0].git.revision, "abc123");
});
test("failed screenshots and speech are recorded; audio stays available and retry works", async (t) => {
  let attempts = 0;
  const { recorder, call } = await create(t, {
    screenshot: async () => {
      throw new Error("No display");
    },
    transcriber: {
      transcribe: async () => {
        if (!attempts++) throw new Error("Model unavailable");
        return { text: "Recovered", language: "en", segments: [] };
      },
    },
  });
  const start = await call("/api/session/start", { project: "demo" });
  await call("/api/recording/toggle", {});
  await call("/api/capture", {});
  await call("/api/session/end", {});
  await recorder.waitIdle();
  let report = await readFile(start.data.report, "utf8");
  assert.match(report, /Screenshot unavailable/);
  assert.match(report, /Model unavailable/);
  assert.match(report, /Original audio/);
  assert.equal(
    (
      await call("/api/transcription/retry", {
        project: "demo",
        sessionId: start.data.id,
        observationId: "001",
      })
    ).status,
    202,
  );
  await recorder.waitIdle();
  report = await readFile(start.data.report, "utf8");
  assert.match(report, /Recovered/);
  assert.doesNotMatch(report, /Model unavailable/);
});
test("queued transcription is recovered after service restart", async (t) => {
  const output = await temporary(t);
  const session = {
    project: "demo",
    id: "2026-12-27-001",
    label: "Demo",
    status: "active",
    startedAt: "2026-12-27T00:00:00Z",
    observations: [
      {
        id: "001",
        kind: "observation",
        capturedAt: "2026-12-27T00:00:01Z",
        screenshot: "screenshots/001.png",
        screenshotStatus: "pending",
        audio: "audio/001.wav",
        recordingStatus: "saved",
        transcriptStatus: "transcribing",
        gitStatus: "pending",
      },
    ],
  };
  const dir = join(output, "demo", session.id);
  await mkdir(join(dir, "audio"), { recursive: true });
  await writeFile(join(dir, "audio/001.wav"), Buffer.alloc(100));
  await writeFile(join(dir, "session.json"), JSON.stringify(session));
  const recorder = new Recorder(settingsFor(output), {
    transcriber: fakeSpeech,
    logger: quiet,
  });
  await recorder.initialize();
  await recorder.waitIdle();
  assert.equal(recorder.status().latest.status, "complete");
  const report = await readFile(join(dir, "REPORT.md"), "utf8");
  assert.match(report, /Nova is sweet/);
  assert.match(report, /Service interrupted during capture/);
});
test("persistent worker protocol and real FFmpeg WAV capture with synthetic audio", async (t) => {
  try {
    execFileSync("ffmpeg", ["-version"], { stdio: "ignore" });
  } catch {
    return t.skip("FFmpeg not installed");
  }
  const folder = await temporary(t);
  const fixture = fileURLToPath(
    new URL("../fixtures/fake-worker.mjs", import.meta.url),
  );
  const worker = new Transcriber(
    { python: process.execPath },
    { args: [fixture], timeoutMs: 10000 },
  );
  t.after(() => worker.close());
  const path = join(folder, "clip.wav");
  const handle = startRecording({ ffmpeg: "ffmpeg", maxSeconds: 5 }, path, [
    "-re",
    "-f",
    "lavfi",
    "-i",
    "sine=frequency=440:sample_rate=16000",
  ]);
  await sleep(650);
  await handle.stop();
  assert.equal((await readFile(path)).subarray(0, 4).toString(), "RIFF");
  const result = await worker.transcribe(path, "Nova");
  assert.match(result.text, /Nova/);
  const child = worker.child;
  await worker.transcribe(path, "Echo");
  assert.equal(worker.child, child);
});

test("dashboard serves no token and rejects unrelated website requests", async (t) => {
  const { base } = await create(t);
  const page = await (await fetch(base)).text();
  assert.match(page, /Playtest Deck/);
  assert.ok(!page.includes(TOKEN));
  const response = await fetch(base + "/api/session/start", {
    method: "POST",
    headers: { origin: "https://example.org", "x-playtest": "deck" },
    body: JSON.stringify({ project: "demo" }),
  });
  assert.equal(response.status, 401);
});
