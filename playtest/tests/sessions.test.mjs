import test from 'node:test';
import assert from 'node:assert/strict';
import { mkdtemp, readFile, writeFile, mkdir, readdir, rm } from 'node:fs/promises';
import { join } from 'node:path';
import { tmpdir } from 'node:os';
import { Recorder } from '../session.mjs';

const FIXTURES = join(process.cwd(), 'playtest', 'fixtures', 'sessions');
const PNG_BASE64 =
	'iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNk+M9QDwADhgGAWjR9ugAAAABJRU5ErkJggg==';

const settingsFor = (outputDir) => ({
	outputDir,
	projects: {
		demo: { label: 'Demo' },
	},
	recording: { ffmpeg: 'ffmpeg', maxSeconds: 30 },
	screenshot: {},
	whisper: {},
});
const quiet = { error() {} };

async function listFiles(dir) {
	const out = [];
	for (const entry of await readdir(dir, { withFileTypes: true })) {
		const full = join(dir, entry.name);
		if (entry.isDirectory()) {
			for (const nested of await listFiles(full)) out.push(entry.name + '/' + nested);
		} else {
			out.push(entry.name);
		}
	}
	return out;
}

async function snapshot(dir) {
	const files = {};
	for (const rel of await listFiles(dir)) {
		files[rel] = await readFile(join(dir, rel));
	}
	return files;
}

async function copyTree(src, dest) {
	await mkdir(dest, { recursive: true });
	for (const entry of await readdir(src, { withFileTypes: true })) {
		const source = join(src, entry.name);
		const target = join(dest, entry.name);
		if (entry.isDirectory()) await copyTree(source, target);
		else await writeFile(target, await readFile(source));
	}
}

const before = await snapshot(FIXTURES);

test('schema2 saved session with multiple screenshots recovers intact', async (t) => {
	const output = await mkdtemp(join(tmpdir(), 'playtest-schema2-saved-'));
	t.after(() => rm(output, { recursive: true, force: true }));
	await copyTree(join(FIXTURES, 'schema2', 'saved'), join(output, 'demo', '2026-12-27-001'));
	const recorder = new Recorder(settingsFor(output), { logger: quiet });
	await recorder.initialize();
	await recorder.waitIdle();
	const session = recorder.sessions.get('demo/2026-12-27-001');
	assert.equal(session.status, 'complete');
	const item = session.observations[0];
	assert.equal(item.screenshots.length, 2);
	assert.equal(item.screenshots[0].screenshotStatus, 'saved');
	assert.equal(item.screenshots[1].screenshotStatus, 'saved');
	const dir = join(output, 'demo', '2026-12-27-001');
	const report = await readFile(join(dir, 'REPORT.md'), 'utf8');
	assert.match(report, /!\[Screenshot 001\]\(screenshots\/001-001\.svg\)/);
	assert.match(report, /!\[Screenshot 001\]\(screenshots\/001-002\.svg\)/);
	const records = (await readFile(join(dir, 'observations.jsonl'), 'utf8'))
		.trim()
		.split('\n')
		.map(JSON.parse);
	assert.equal(records[0].screenshots.length, 2);
});

test('pending screenshots resolve to saved or failed on recovery', async (t) => {
	const output = await mkdtemp(join(tmpdir(), 'playtest-schema2-pending-'));
	t.after(() => rm(output, { recursive: true, force: true }));
	await copyTree(join(FIXTURES, 'schema2', 'pending'), join(output, 'demo', '2026-12-27-002'));
	const recorder = new Recorder(settingsFor(output), { logger: quiet });
	await recorder.initialize();
	await recorder.waitIdle();
	const session = recorder.sessions.get('demo/2026-12-27-002');
	assert.equal(session.status, 'complete');
	const shots = session.observations[0].screenshots;
	assert.equal(shots[0].screenshotStatus, 'saved');
	assert.equal(shots[1].screenshotStatus, 'failed');
	assert.match(shots[1].screenshotError, /Service interrupted during capture/);
	const dir = join(output, 'demo', '2026-12-27-002');
	const report = await readFile(join(dir, 'REPORT.md'), 'utf8');
	assert.match(report, /!\[Screenshot 001\]\(screenshots\/001-001\.svg\)/);
	assert.match(report, /Screenshot unavailable: Service interrupted during capture/);
});

test('failed schema2 session keeps failures after recovery', async (t) => {
	const output = await mkdtemp(join(tmpdir(), 'playtest-schema2-failed-'));
	t.after(() => rm(output, { recursive: true, force: true }));
	await copyTree(join(FIXTURES, 'schema2', 'failed'), join(output, 'demo', '2026-12-27-003'));
	const recorder = new Recorder(settingsFor(output), { logger: quiet });
	await recorder.initialize();
	await recorder.waitIdle();
	const session = recorder.sessions.get('demo/2026-12-27-003');
	assert.equal(session.status, 'complete');
	assert.equal(session.observations[0].screenshots[0].screenshotStatus, 'failed');
	assert.equal(session.observations[0].transcriptStatus, 'failed');
	const dir = join(output, 'demo', '2026-12-27-003');
	const report = await readFile(join(dir, 'REPORT.md'), 'utf8');
	assert.match(report, /Screenshot unavailable/);
	assert.match(report, /Transcription failed/);
});

test('legacy schema1 single screenshot recovers with relative link', async (t) => {
	const output = await mkdtemp(join(tmpdir(), 'playtest-schema1-legacy-'));
	t.after(() => rm(output, { recursive: true, force: true }));
	await copyTree(join(FIXTURES, 'schema1', 'legacy'), join(output, 'demo', '2026-12-26-001'));
	// Materialize the legacy real PNG fixture into the temp copy from base64.
	await mkdir(join(output, 'demo', '2026-12-26-001', 'screenshots'), { recursive: true });
	await writeFile(
		join(output, 'demo', '2026-12-26-001', 'screenshots', '001.png'),
		Buffer.from(PNG_BASE64, 'base64')
	);
	assert.deepEqual(
		(await readFile(join(output, 'demo', '2026-12-26-001', 'screenshots', '001.png'))).subarray(
			0,
			4
		),
		Buffer.from([0x89, 0x50, 0x4e, 0x47])
	);
	const recorder = new Recorder(settingsFor(output), { logger: quiet });
	await recorder.initialize();
	await recorder.waitIdle();
	const session = recorder.sessions.get('demo/2026-12-26-001');
	assert.equal(session.status, 'complete');
	assert.equal(session.observations[0].screenshotStatus, 'saved');
	const dir = join(output, 'demo', '2026-12-26-001');
	const report = await readFile(join(dir, 'REPORT.md'), 'utf8');
	assert.match(report, /!\[Observation 001\]\(screenshots\/001\.png\)/);
});

test('fixtures remain unchanged after recovery runs', async () => {
	const after = await snapshot(FIXTURES);
	assert.deepEqual(before, after);
});
