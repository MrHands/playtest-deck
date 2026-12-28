import { mkdir, readdir, readFile, stat } from "node:fs/promises";
import { join } from "node:path";
import { validId, kinds } from "./config.mjs";
import { persist } from "./report.mjs";
import { captureScreenshot, startRecording, gitInfo } from "./media.mjs";

export class RequestError extends Error {
  constructor(status, message) {
    super(message);
    this.status = status;
  }
}
const date = () => new Date().toISOString();
const localDay = () => {
  const now = new Date();
  return [
    now.getFullYear(),
    String(now.getMonth() + 1).padStart(2, "0"),
    String(now.getDate()).padStart(2, "0"),
  ].join("-");
};
export const shots = (item) =>
  item.screenshots ?? (item.screenshot ? [item] : []);
const busy = (item) =>
  ["recording", "stopping"].includes(item.recordingStatus) ||
  ["queued", "transcribing"].includes(item.transcriptStatus) ||
  shots(item).some((x) => x.screenshotStatus === "pending") ||
  item.gitStatus === "pending";

export class Recorder {
  constructor(
    settings,
    {
      transcriber,
      screenshot = captureScreenshot,
      record = startRecording,
      git = gitInfo,
      notify = () => {},
      logger = console,
    } = {},
  ) {
    this.settings = settings;
    this.transcriber = transcriber;
    this.screenshot = screenshot;
    this.record = record;
    this.git = git;
    this.notify = notify;
    this.logger = logger;
    this.active = null;
    this.latest = null;
    this.recording = null;
    this.sessions = new Map();
    this.lock = Promise.resolve();
    this.queue = Promise.resolve();
    this.jobs = new Set();
    this.closing = false;
  }
  serial(fn) {
    const next = this.lock.then(fn);
    this.lock = next.catch(() => {});
    return next;
  }
  track(promise) {
    this.jobs.add(promise);
    promise
      .catch((error) => this.logger.error("Background job:", error.message))
      .finally(() => this.jobs.delete(promise));
  }
  key(session) {
    return session.project + "/" + session.id;
  }
  directory(session) {
    return join(this.settings.outputDir, session.project, session.id);
  }
  async save(session) {
    if (session.status === "finalizing" && !session.observations.some(busy)) {
      session.status = "complete";
      session.completedAt = date();
      await persist(session, this.directory(session));
      this.notify("Report complete: " + session.id, "saved");
    } else await persist(session, this.directory(session));
  }
  async initialize() {
    await mkdir(this.settings.outputDir, { recursive: true, mode: 0o700 });
    const pending = [];
    // Recover unfinished files and retry clips whose transcription was interrupted.
    for (const project of await readdir(this.settings.outputDir, {
      withFileTypes: true,
    })) {
      if (!project.isDirectory() || !validId(project.name)) continue;
      for (const folder of await readdir(
        join(this.settings.outputDir, project.name),
        {
          withFileTypes: true,
        },
      )) {
        if (
          !folder.isDirectory() ||
          !/^\d{4}-\d{2}-\d{2}-\d{3,}$/.test(folder.name)
        )
          continue;
        let session;
        try {
          session = JSON.parse(
            await readFile(
              join(
                this.settings.outputDir,
                project.name,
                folder.name,
                "session.json",
              ),
              "utf8",
            ),
          );
        } catch {
          continue;
        }
        if (
          session.project !== project.name ||
          session.id !== folder.name ||
          !Array.isArray(session.observations)
        )
          continue;
        this.sessions.set(this.key(session), session);
        if (!this.latest || session.startedAt > this.latest.startedAt)
          this.latest = session;
        if (session.status === "complete") {
          await this.save(session);
          continue;
        }
        session.status = "finalizing";
        session.endedAt ??= date();
        for (const item of session.observations) {
          for (const shot of shots(item))
            if (shot.screenshotStatus === "pending") {
              const exists =
                (
                  await stat(
                    join(this.directory(session), shot.screenshot),
                  ).catch(() => null)
                )?.size > 8;
              shot.screenshotStatus = exists ? "saved" : "failed";
              if (!exists)
                shot.screenshotError = "Service interrupted during capture";
            }
          if (item.gitStatus === "pending") item.gitStatus = "unavailable";
          if (["recording", "stopping"].includes(item.recordingStatus)) {
            item.audioAvailable =
              (
                await stat(join(this.directory(session), item.audio)).catch(
                  () => null,
                )
              )?.size > 44;
            item.recordingStatus = "interrupted";
            item.recordingError =
              "Service interrupted during recording; original file retained if present";
            item.transcriptStatus = "none";
          }
          if (["queued", "transcribing"].includes(item.transcriptStatus)) {
            item.transcriptStatus = "queued";
            pending.push([session, item]);
          }
        }
        await this.save(session);
      }
    }
    for (const [session, item] of pending) this.enqueue(session, item);
  }
  async start(project) {
    if (!validId(project) || !Object.hasOwn(this.settings.projects, project))
      throw new RequestError(400, "Unknown project");
    if (this.active)
      throw new RequestError(409, "A playtest is already active");
    const info = this.settings.projects[project];
    const parent = join(this.settings.outputDir, project);
    await mkdir(parent, { recursive: true, mode: 0o700 });
    let id, directory;
    for (let n = 1; ; n++) {
      id = localDay() + "-" + String(n).padStart(3, "0");
      directory = join(parent, id);
      try {
        await mkdir(directory, { mode: 0o700 });
        break;
      } catch (error) {
        if (error.code !== "EEXIST") throw error;
      }
    }
    await mkdir(join(directory, "screenshots"));
    await mkdir(join(directory, "audio"));
    const session = {
      schema: 2,
      project,
      id,
      label: info.label,
      startedAt: date(),
      status: "active",
      observations: [],
      git: null,
    };
    await this.save(session);
    this.active = this.latest = session;
    this.sessions.set(this.key(session), session);
    this.track(
      Promise.resolve()
        .then(() => this.git(info.repo))
        .then((git) =>
          this.serial(async () => {
            session.git = git;
            await this.save(session);
          }),
        ),
    );
    this.notify("Playtest started: " + info.label, "start");
    return this.describe(session);
  }
  requireActive(project) {
    if (!this.active) throw new RequestError(409, "Start a playtest first");
    if (project && project !== this.active.project)
      throw new RequestError(409, "A different project is active");
    return this.active;
  }
  async add(session, kind, audio) {
    if (!kinds.includes(kind))
      throw new RequestError(400, "Unknown observation kind");
    const id = String(session.observations.length + 1).padStart(3, "0");
    const item = {
      id,
      kind,
      capturedAt: date(),
      screenshots: [],
      gitStatus: "pending",
      recordingStatus: audio ? "recording" : "none",
      transcriptStatus: audio ? "waiting" : "none",
    };
    if (audio) item.audio = "audio/" + id + ".wav";
    session.observations.push(item);
    const info = this.settings.projects[session.project];
    this.track(
      Promise.resolve()
        .then(() => this.git(info?.repo))
        .catch(() => null)
        .then((git) =>
          this.serial(async () => {
            item.git = git;
            item.gitStatus = git ? "saved" : "unavailable";
            await this.save(session);
          }),
        ),
    );
    await this.save(session);
    return item;
  }
  async capture({ project, kind = "screenshot" } = {}) {
    const session = this.requireActive(project);
    if (!["bookmark", "screenshot"].includes(kind))
      throw new RequestError(400, "Unknown screenshot kind");
    const attached =
      this.recording?.session === session &&
      this.recording.item.recordingStatus === "recording";
    const item = attached
      ? this.recording.item
      : await this.add(session, kind, false);
    const suffix = attached
      ? "-" + String(item.screenshots.length + 1).padStart(3, "0")
      : "";
    const shot = {
      kind,
      capturedAt: date(),
      screenshot: "screenshots/" + item.id + suffix + ".png",
      screenshotStatus: "pending",
    };
    item.screenshots.push(shot);
    // Launch desktop capture immediately on receipt; failures are independent of audio.
    const screenshot = Promise.resolve().then(() =>
      this.screenshot(
        this.settings.screenshot,
        join(this.directory(session), shot.screenshot),
      ),
    );
    this.track(
      screenshot.then(
        () =>
          this.serial(async () => {
            shot.screenshotStatus = "saved";
            await this.save(session);
            this.notify("Screenshot saved for " + item.id, "saved");
          }),
        (error) =>
          this.serial(async () => {
            shot.screenshotStatus = "failed";
            shot.screenshotError = error.message;
            await this.save(session);
            this.notify("Screenshot failed for " + item.id, "error");
          }),
      ),
    );
    await this.save(session);
    return { id: item.id, recording: attached, screenshot: shot.screenshot };
  }
  async toggle({ project, kind = "observation" } = {}) {
    const session = this.requireActive(project);
    if (this.recording) {
      if (
        this.recording.session !== session ||
        this.recording.item.recordingStatus === "stopping"
      )
        throw new RequestError(409, "Previous recording is stopping");
      await this.stopRecording();
      return {
        recording: false,
        id: this.recording?.item.id,
        status: "stopping",
      };
    }
    const item = await this.add(session, kind, true);
    let handle;
    try {
      handle = this.record(
        this.settings.recording,
        join(this.directory(session), item.audio),
      );
    } catch (error) {
      item.recordingStatus = "failed";
      item.recordingError = error.message;
      item.transcriptStatus = "none";
      await this.save(session);
      this.notify("Recording failed: " + error.message, "error");
      throw new RequestError(503, error.message);
    }
    this.recording = { session, item, handle };
    this.track(
      handle.done.then(
        () =>
          this.serial(async () => {
            this.recording = null;
            item.recordingStatus = "saved";
            item.transcriptStatus = "queued";
            await this.save(session);
            this.enqueue(session, item);
          }),
        (error) =>
          this.serial(async () => {
            this.recording = null;
            item.recordingStatus = "failed";
            item.recordingError = error.message;
            item.transcriptStatus = "none";
            item.audioAvailable =
              (
                await stat(join(this.directory(session), item.audio)).catch(
                  () => null,
                )
              )?.size > 44;
            await this.save(session);
            this.notify("Recording failed: " + error.message, "error");
          }),
      ),
    );
    this.notify("Recording " + kind + " " + item.id, "start");
    return { recording: true, id: item.id };
  }
  async stopRecording() {
    const current = this.recording;
    if (!current || current.item.recordingStatus === "stopping") return;
    current.item.recordingStatus = "stopping";
    current.handle.stop().catch(() => {});
    await this.save(current.session);
    this.notify("Recording stopped; transcription will follow", "stop");
  }
  enqueue(session, item) {
    const run = this.queue.then(async () => {
      await this.serial(async () => {
        item.transcriptStatus = "transcribing";
        await this.save(session);
      });
      let result, error;
      try {
        result = await this.transcriber.transcribe(
          join(this.directory(session), item.audio),
          this.settings.projects[session.project]?.prompt,
        );
      } catch (err) {
        error = err;
      }
      await this.serial(async () => {
        if (error) {
          item.transcriptStatus = "failed";
          item.transcriptError = error.message;
          this.notify("Transcription failed for " + item.id, "error");
        } else {
          item.transcriptStatus = "saved";
          item.transcript = result.text;
          item.language = result.language;
          item.segments = result.segments;
          delete item.transcriptError;
          this.notify("Observation " + item.id + " transcribed", "saved");
        }
        await this.save(session);
      });
    });
    this.queue = run.catch(() => {});
    this.track(run);
  }
  async end({ project } = {}) {
    const session = this.requireActive(project);
    if (this.recording?.session === session) await this.stopRecording();
    session.endedAt = date();
    session.status = "finalizing";
    this.active = null;
    await this.save(session);
    return this.describe(session);
  }
  async retry({ project, sessionId, observationId } = {}) {
    if (
      !validId(project) ||
      typeof sessionId !== "string" ||
      typeof observationId !== "string"
    )
      throw new RequestError(
        400,
        "Project, sessionId and observationId required",
      );
    const session = this.sessions.get(project + "/" + sessionId);
    const item = session?.observations.find((x) => x.id === observationId);
    if (
      !item ||
      item.recordingStatus !== "saved" ||
      item.transcriptStatus !== "failed"
    )
      throw new RequestError(
        409,
        "Only failed transcriptions with saved audio can be retried",
      );
    item.transcriptStatus = "queued";
    delete item.transcriptError;
    if (session.status === "complete") session.status = "finalizing";
    await this.save(session);
    this.enqueue(session, item);
    return { id: item.id, status: "queued" };
  }
  describe(session) {
    if (!session) return null;
    return {
      project: session.project,
      id: session.id,
      status: session.status,
      report: join(this.directory(session), "REPORT.md"),
      observations: session.observations.length,
      pending: session.observations.filter(busy).length,
      failures: session.observations.filter(
        (x) =>
          x.transcriptStatus === "failed" ||
          x.recordingStatus === "failed" ||
          x.recordingStatus === "interrupted" ||
          shots(x).some((y) => y.screenshotStatus === "failed"),
      ).length,
    };
  }
  status() {
    return {
      projects: Object.entries(this.settings.projects).map(([id, p]) => ({
        id,
        label: p.label,
      })),
      entries: (this.latest?.observations ?? []).map((item) => ({
        id: item.id,
        kind: item.kind,
        time: item.capturedAt,
        transcript: item.transcript,
        status:
          item.transcriptStatus === "none"
            ? item.recordingStatus
            : item.transcriptStatus,
        retryable: item.transcriptStatus === "failed",
        error: item.recordingError || item.transcriptError,
        images: shots(item).map((x) => ({
          kind: x.kind,
          status: x.screenshotStatus,
          error: x.screenshotError,
        })),
      })),
      active: this.describe(this.active),
      latest: this.describe(this.latest),
      recording: this.recording
        ? {
            id: this.recording.item.id,
            state: this.recording.item.recordingStatus,
          }
        : null,
      pending: [...this.sessions.values()].reduce(
        (sum, s) => sum + s.observations.filter(busy).length,
        0,
      ),
    };
  }
  async waitIdle() {
    while (this.jobs.size) await Promise.allSettled([...this.jobs]);
    await this.lock;
  }
  async shutdown() {
    this.closing = true;
    await this.serial(async () => {
      if (this.active) await this.end();
      else if (this.recording) await this.stopRecording();
    });
    await this.waitIdle();
    this.transcriber.close?.();
  }
}
