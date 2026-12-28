import { keys } from "./keys.js";
const $ = (id) => document.getElementById(id);
const project = $("project");
let busy = false,
  polling = false,
  current;
const buttons = keys.map(([label, color, path, route, kind]) => {
  const b = document.createElement("button");
  b.innerHTML =
    '<svg aria-hidden="true" viewBox="0 0 24 24" fill="none" stroke="' +
    color +
    '" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="' +
    path +
    '"/></svg><span>' +
    label +
    "</span>";
  b.disabled = true;
  b.onclick = () => run(route, kind);
  $("keys").append(b);
  return b;
});
async function api(route, body) {
  const res = await fetch("/api/" + route, {
    headers: { "X-Playtest": "deck", "Content-Type": "application/json" },
    method: body ? "POST" : "GET",
    body: JSON.stringify(body),
    signal: AbortSignal.timeout(6000),
  });
  const data = await res.json();
  if (!res.ok) throw Error(data.error);
  return data;
}
async function run(route, kind) {
  if (busy) return;
  busy = true;
  $("error").textContent = "";
  try {
    if (route === "report") {
      document.querySelector("pre").textContent = (await api(route)).text;
      document.querySelector("dialog").showModal();
    } else {
      const data = { kind, project: project.value };
      if (route === "capture" && $("delay").checked) {
        const before = await api("status");
        for (let n = 3; n; n--) {
          $("hint").textContent = "Switch to the game · " + n;
          await new Promise((resolve) => setTimeout(resolve, 1000));
        }
        const after = await api("status");
        if (
          before.active?.id !== after.active?.id ||
          JSON.stringify(before.recording) !== JSON.stringify(after.recording)
        )
          throw Error("Session or recording changed. Screenshot cancelled.");
      }
      await api(route, data);
    }
  } catch (e) {
    $("error").textContent = e.message;
  } finally {
    busy = false;
    refresh();
  }
}
$("close").onclick = () => document.querySelector("dialog").close();
function draw(s) {
  const { active, latest, entries, recording: r } = s;
  if (!project.length)
    for (const p of s.projects) project.add(new Option(p.label, p.id));
  if (active) project.value = active.project;
  project.disabled = !!active;
  $("connection").textContent = "● Local recorder";
  $("state").textContent = r
    ? "● " + r.state.toUpperCase() + " #" + r.id
    : active
      ? "Live · " + active.id
      : latest
        ? "Session " + latest.status
        : "Ready to start";
  $("hint").textContent =
    r?.state === "recording"
      ? "Screenshots attach to #" + r.id
      : active
        ? "Screenshots save separately"
        : "";
  buttons.forEach((b, i) => {
    const [label, , , route, kind] = keys[i];
    const live =
      route === "recording/toggle" &&
      r &&
      entries.find((x) => x.id === r.id)?.kind === kind;
    b.classList.toggle("live", !!live);
    b.lastChild.textContent = live ? "Stop recording" : label;
    b.disabled =
      i === 0
        ? !!active || !!r || !project.value
        : i === 7
          ? !latest
          : !active ||
            (route === "recording/toggle" &&
              !!r &&
              (!live || r.state === "stopping"));
  });
  $("count").textContent = latest
    ? [
        latest.project,
        latest.id,
        entries.length === 1 ? "1 entry" : entries.length + " entries",
        latest.pending + " pending",
      ].join(" · ")
    : "";
  const log = $("log");
  const signature = JSON.stringify(entries);
  if (signature === current) return;
  current = signature;
  log.textContent = entries.length
    ? ""
    : "Your screenshots and spoken notes will appear here.";
  for (const x of entries.reverse()) {
    const row = document.createElement("article"),
      title = document.createElement("b");
    title.textContent =
      "#" +
      x.id +
      "  " +
      x.kind +
      "  ·  " +
      new Date(x.time).toLocaleTimeString();
    row.append(
      title,
      document.createElement("br"),
      x.error || x.transcript || (x.status === "none" ? "" : x.status),
    );
    if (x.error) row.className = "bad";
    for (const img of x.images)
      row.append("  ·  " + img.kind + " " + (img.error || img.status));
    if (x.status === "failed" && x.error && s.entries && x.retryable) {
      const retry = document.createElement("button");
      retry.textContent = "Retry transcription";
      retry.onclick = async () => {
        try {
          await api("transcription/retry", {
            project: latest.project,
            sessionId: latest.id,
            observationId: x.id,
          });
          refresh();
        } catch (e) {
          $("error").textContent = e.message;
        }
      };
      row.append(retry);
    }
    log.append(row);
  }
}
async function refresh() {
  if (busy || polling) return;
  polling = true;
  try {
    const s = await api("status");
    if (!busy) draw(s);
  } catch {
    $("connection").textContent = "Disconnected";
    buttons.forEach((b) => (b.disabled = true));
  } finally {
    polling = false;
  }
}
refresh();
setInterval(refresh, 900);
