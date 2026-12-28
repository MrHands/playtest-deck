import { mkdir, writeFile, chmod } from "node:fs/promises";
import { join } from "node:path";
import { root, readSettings } from "./config.mjs";
import { keys } from "../web/keys.js";

const { projects } = await readSettings();
const out = join(root, "mirabox");
await mkdir(out, { recursive: true });
const windows = process.platform === "win32";
const quote = (s) => "'" + s.replaceAll("'", "'\\''") + "'";
const rows = ["Key\tApp/File\tArguments\tIcon"];
const actions = [
  ...Object.keys(projects).map((id) => ["start-" + id, 0]),
  ["dictate", 1],
  ["capture", 2],
  ["end-test", 3],
  ["bug", 4],
  ["love", 5],
  ["bookmark", 6],
  ["report", 7],
];
for (const [action, index] of actions) {
  const [, color, path] = keys[index];
  const file = join(out, action + (windows ? ".vbs" : ".sh"));
  const env = "--env-file=" + join(root, ".env");
  const script = join(root, "playtest", "action.mjs");
  const command = [process.execPath, env, script, action];
  const content = windows
    ? 'CreateObject("WScript.Shell").Run "' +
      command.map((x) => '""' + x + '""').join(" ") +
      '", 0, False\r\n'
    : "#!/bin/sh\nexec " + command.map(quote).join(" ") + "\n";
  await writeFile(file, content);
  if (!windows) await chmod(file, 0o755);
  const icon = join(out, action + ".svg");
  await writeFile(
    icon,
    '<svg xmlns="http://www.w3.org/2000/svg" width="144" height="144" viewBox="-5 -5 34 34"><rect x="-5" y="-5" width="34" height="34" rx="5" fill="#20222e"/><path d="' +
      path +
      '" stroke="' +
      color +
      '" fill="none" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"/></svg>',
  );
  rows.push(
    [
      action,
      windows ? "wscript.exe" : file,
      windows ? '"' + file + '"' : "",
      icon,
    ].join("\t"),
  );
}
await writeFile(join(out, "buttons.tsv"), rows.join("\n") + "\n");
console.log(rows.join("\n"));
