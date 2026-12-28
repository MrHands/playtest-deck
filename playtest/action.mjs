import { appendFile } from "node:fs/promises";
import { spawn } from "node:child_process";
import { resolve } from "node:path";
import { parseArgs } from "node:util";
import { root, validId } from "./config.mjs";
import { notify } from "./notify.mjs";

const recorderUrl = "http://127.0.0.1:" + (process.env.PLAYTEST_PORT || "8765");

function usage() {
  return `Usage: npm run action -- <action> [args]

Sends one playtest action to the local recorder.

Actions:
  start-<project>                 start a playtest session
  dictate, bug, love              start/stop a classified spoken observation
  capture, bookmark               take a screenshot (bookmark also classifies it)
  end-test                        stop any open recording and finalize the report
  status                          show recorder status
  report                          open the current or latest report
  retry <project> <sessionId> <observationId>
                                  retry a failed transcription

Options:
  -h, --help  show this help

Examples:
  npm run action -- start-game
  npm run action -- dictate
  npm run action -- retry game 2026-12-27-001 001`;
}

function parseArguments(argv) {
  const { values, positionals } = parseArgs({
    args: argv,
    allowPositionals: true,
    options: { help: { type: "boolean", short: "h", default: false } },
  });
  if (values.help) return { help: true };
  const [action, ...extra] = positionals;
  if (!action) throw new Error("Missing action");
  if (action === "retry") {
    if (extra.length !== 3)
      throw new Error("retry requires <project> <sessionId> <observationId>");
  } else if (extra.length > 0) {
    throw new Error(`Unexpected argument: ${extra[0]}`);
  }
  if (
    !["status", "report", "retry"].includes(action) &&
    !validId(action) &&
    !(action.startsWith("start-") && validId(action.slice(6)))
  ) {
    throw new Error(`Unknown action: ${action}`);
  }
  return { help: false, action, extra };
}

async function request(url, token, value) {
  if (!token) throw new Error("Run npm run setup first");
  const response = await fetch(url, {
    method: value === undefined ? "GET" : "POST",
    headers: {
      Authorization: "Bearer " + token,
      ...(value === undefined ? {} : { "Content-Type": "application/json" }),
    },
    ...(value === undefined ? {} : { body: JSON.stringify(value) }),
    signal: AbortSignal.timeout(10000),
  });
  const result = await response.json();
  if (!response.ok) {
    throw new Error(
      result.error || "HTTP " + response.status + ": " + JSON.stringify(result),
    );
  }
  return result;
}

function openReport(file) {
  const command = process.platform === "win32" ? "explorer.exe" : "xdg-open";
  const child = spawn(command, [file], {
    detached: true,
    stdio: "ignore",
    windowsHide: true,
  });
  child.on("error", (error) => console.error(error.message));
  child.unref();
}

async function main() {
  let options;
  try {
    options = parseArguments(process.argv.slice(2));
  } catch (error) {
    console.error(error instanceof Error ? error.message : String(error));
    console.error(usage());
    process.exitCode = 1;
    return;
  }
  if (options.help) {
    console.log(usage());
    return;
  }

  const { action, extra } = options;
  try {
    let result;
    if (action === "status" || action === "report") {
      result = await request(
        recorderUrl + "/api/status",
        process.env.PLAYTEST_TOKEN,
      );
      if (action === "report") {
        const report = (result.active ?? result.latest)?.report;
        if (!report) throw new Error("No report exists yet");
        openReport(report);
      }
    } else if (action === "retry") {
      const [project, sessionId, observationId] = extra;
      result = await request(
        recorderUrl + "/api/transcription/retry",
        process.env.PLAYTEST_TOKEN,
        { project, sessionId, observationId },
      );
    } else {
      const actions = new Map([
        ["dictate", ["recording/toggle", { kind: "observation" }]],
        ["bug", ["recording/toggle", { kind: "bug" }]],
        ["love", ["recording/toggle", { kind: "positive" }]],
        ["capture", ["capture", {}]],
        ["bookmark", ["capture", { kind: "bookmark" }]],
        ["end-test", ["session/end", {}]],
      ]);
      const route = action.startsWith("start-")
        ? ["session/start", { project: action.slice(6) }]
        : actions.get(action);
      if (!route) throw new Error("Unknown action");
      result = await request(
        recorderUrl + "/api/" + route[0],
        process.env.PLAYTEST_TOKEN,
        route[1],
      );
    }
    console.log(JSON.stringify(result, null, 2));
  } catch (error) {
    const message =
      new Date().toISOString() + " " + action + ": " + error.message;
    console.error(message);
    notify("Deck action failed: " + action, "error");
    await appendFile(
      resolve(root, "playtest/action.log"),
      message + "\n",
    ).catch(() => {});
    process.exitCode = 1;
  }
}

await main();
