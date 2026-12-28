import { createInterface } from 'node:readline';
import { stat } from 'node:fs/promises';
for await (const line of createInterface({ input: process.stdin })) {
	const request = JSON.parse(line);
	const audio = await stat(request.audio);
	if (audio.size < 44) {
		console.log(JSON.stringify({ id: request.id, error: 'Invalid test audio' }));
		continue;
	}
	console.log(
		JSON.stringify({
			id: request.id,
			text: 'Nova has an interesting request.',
			language: 'en',
			segments: [{ start: 0, end: 1, text: 'Nova has an interesting request.' }],
		})
	);
}
