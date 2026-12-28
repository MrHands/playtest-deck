import { readFileSync } from "node:fs";
import { renderReport } from "./report.mjs";
import { createServer } from "node:http";
import { timingSafeEqual } from "node:crypto";
import { resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { readSettings, root } from "./config.mjs";
import { Recorder, RequestError } from "./session.mjs";
import { Transcriber } from "./transcriber.mjs";
import { notify } from "./notify.mjs";

const same = (a, b) => {
  const x = Buffer.from(a ?? "");
  const y = Buffer.from(b ?? "");
  return x.length === y.length && timingSafeEqual(x, y);
};

function send(res, status, value) {
  res.writeHead(status, {
    "Content-Type": "application/json; charset=utf-8",
    "Cache-Control": "no-store",
    "X-Content-Type-Options": "nosniff",
  });
  res.end(JSON.stringify(value));
}

async function body(req) {
  let length = 0;
  const chunks = [];
  for await (const chunk of req) {
    length += chunk.length;
    if (length > 16384) throw new RequestError(413, "Request body too large");
    chunks.push(chunk);
  }
  if (!length) return {};
  try {
    const value = JSON.parse(Buffer.concat(chunks).toString("utf8"));
    if (!value || Array.isArray(value) || typeof value !== "object")
      throw new Error();
    return value;
  } catch {
    throw new RequestError(400, "Expected a JSON object");
  }
}

export function createPlaytestServer(recorder, token) {
  if (typeof token !== "string" || token.length < 24)
    throw new Error("PLAYTEST_TOKEN must contain at least 24 characters");
  const actions = new Map([
    ["/api/session/start", (value) => recorder.start(value.project)],
    ["/api/recording/toggle", (value) => recorder.toggle(value)],
    ["/api/capture", (value) => recorder.capture(value)],
    ["/api/session/end", (value) => recorder.end(value)],
    ["/api/transcription/retry", (value) => recorder.retry(value)],
  ]);
  const assets = new Map(
    ["index.html", "deck.js", "deck.css", "keys.js"].map((file, i) => [
      i ? "/" + file : "/",
      [
        ["text/html", "text/javascript", "text/css", "text/javascript"][i],
        readFileSync(new URL("../web/" + file, import.meta.url)),
      ],
    ]),
  );
  const server = createServer(async (req, res) => {
    const local =
      req.headers.host === "127.0.0.1:" + req.socket.localPort &&
      req.socket.remoteAddress === "127.0.0.1";
    if (local && req.method === "GET" && assets.has(req.url)) {
      const [type, data] = assets.get(req.url);
      res.writeHead(200, {
        "Content-Type": type + "; charset=utf-8",
        "Cache-Control": "no-store",
        "Content-Security-Policy":
          "default-src 'self'; frame-ancestors 'none'; base-uri 'none'; object-src 'none'",
      });
      return res.end(data);
    }
    const web =
      local &&
      req.headers["x-playtest"] === "deck" &&
      req.headers["sec-fetch-site"] === "same-origin" &&
      (!req.headers.origin ||
        req.headers.origin === "http://" + req.headers.host);
    if (!web && !same(req.headers.authorization, "Bearer " + token))
      return send(res, 401, { error: "Unauthorized" });
    if (req.method === "GET" && req.url === "/api/report")
      return send(res, 200, {
        text: recorder.latest ? renderReport(recorder.latest) : "",
      });
    if (req.method === "GET" && req.url === "/api/status")
      return send(res, 200, recorder.status());
    if (req.method !== "POST" || !actions.has(req.url))
      return send(res, 404, { error: "Unknown endpoint" });
    if (recorder.closing)
      return send(res, 503, { error: "Recorder is shutting down" });
    try {
      const value = await body(req);
      const outcome = await recorder.serial(() => actions.get(req.url)(value));
      send(res, 202, outcome);
    } catch (error) {
      if (!res.destroyed)
        send(res, error.status ?? 500, {
          error: error.status ? error.message : "Recorder failed; see host log",
        });
      if (!error.status) recorder.logger.error(error);
      if (error.status !== 413)
        recorder.notify("Action failed: " + error.message, "error");
    }
  });
  server.requestTimeout = 5000;
  server.headersTimeout = 5000;
  return server;
}

async function main() {
  const token = process.env.PLAYTEST_TOKEN;
  const settings = await readSettings(
    resolve(
      process.env.PLAYTEST_CONFIG || resolve(root, "playtest/config.json"),
    ),
  );
  const port = Number(process.env.PLAYTEST_PORT ?? 8765);
  const host = "127.0.0.1";
  if (!Number.isInteger(port) || port < 1 || port > 65535)
    throw new Error("Invalid PLAYTEST_PORT");
  const recorder = new Recorder(settings, {
    transcriber: new Transcriber(settings.whisper),
    notify,
  });
  const server = createPlaytestServer(recorder, token);
  await recorder.initialize();
  server.listen(port, host, () =>
    console.log("Playtest Recorder listening on http://" + host + ":" + port),
  );
  server.on("error", (error) => {
    console.error(error.message);
    recorder.transcriber.close();
    process.exitCode = 1;
  });
  let shuttingDown = false;
  async function stop() {
    if (shuttingDown) return;
    shuttingDown = true;
    server.close();
    console.log("Finishing outstanding recordings and transcription jobs...");
    try {
      await recorder.shutdown();
    } catch (error) {
      console.error(error);
      process.exitCode = 1;
      recorder.transcriber.close();
    }
  }
  process.once("SIGINT", stop);
  process.once("SIGTERM", stop);
}

if (
  process.argv[1] &&
  resolve(process.argv[1]) === fileURLToPath(import.meta.url)
) {
  try {
    await main();
  } catch (error) {
    console.error(error.message);
    process.exitCode = 1;
  }
}
