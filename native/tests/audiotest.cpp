#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include "audiorecorder.hpp"
#include "audiotest.hpp"
#include "transcriptionqueue.hpp"
#include "workeradapter.hpp"

namespace
{
	QString pythonExecutable()
	{
		QString python = QStandardPaths::findExecutable(QStringLiteral("python"));
		if (python.isEmpty())
		{
			python = QStandardPaths::findExecutable(QStringLiteral("python3"));
		}
		return python;
	}

	struct TranscriptionOutcome
	{
		bool m_done = false;
		bool m_ok = false;
		deck::TranscriptResult m_result;
		QString m_error;
		int m_callbacks = 0;
	};

	void startTranscription(
		deck::WorkerAdapter& adapter,
		const QString& requestId,
		const QString& audio,
		const QString& prompt,
		TranscriptionOutcome& outcome
	)
	{
		outcome = TranscriptionOutcome{};
		adapter.transcribe(
			requestId,
			audio,
			prompt,
			[&outcome](const deck::TranscriptResult& result, const QString& error)
			{
				++outcome.m_callbacks;
				outcome.m_done = true;
				outcome.m_ok = error.isEmpty();
				outcome.m_result = result;
				outcome.m_error = error;
			}
		);
	}

	QString fakeWorkerPath()
	{
		return QStringLiteral(DECK_FAKEWORKER_PATH);
	}
} // namespace

void AudioTest::wavHeaderIsWellFormedAndBounded()
{
	const QByteArray header = deck::AudioRecorder::wavHeader(100, 16000, 1, 16);
	QCOMPARE(header.size(), 44);
	QCOMPARE(header.mid(0, 4), QByteArray("RIFF"));
	QCOMPARE(header.mid(8, 4), QByteArray("WAVE"));
	QCOMPARE(header.mid(12, 4), QByteArray("fmt "));
	QCOMPARE(header.mid(36, 4), QByteArray("data"));
	QCOMPARE(static_cast<quint8>(header.at(4)), quint8(136));
	QCOMPARE(static_cast<quint8>(header.at(5)), quint8(0));
	QCOMPARE(static_cast<quint8>(header.at(40)), quint8(100));
	QCOMPARE(static_cast<quint8>(header.at(24)), quint8(0x80));
	QCOMPARE(static_cast<quint8>(header.at(25)), quint8(0x3E));
	QCOMPARE(static_cast<quint8>(header.at(28)), quint8(0x00));
	QCOMPARE(static_cast<quint8>(header.at(29)), quint8(0x7D));
	QVERIFY(deck::AudioRecorder::wavHeader(100, 0).isEmpty());
	QVERIFY(deck::AudioRecorder::wavHeader(100, 16000, 0).isEmpty());
	QVERIFY(deck::AudioRecorder::wavHeader(100, 16000, 1, 0).isEmpty());
	QVERIFY(deck::AudioRecorder::wavHeader(0xFFFFFFFFu, 16000, 1, 16).isEmpty());
}

void AudioTest::workerAdapterRoundTripsOfflineMalformedAndCrashRecovery()
{
	const QString python = pythonExecutable();
	if (python.isEmpty())
	{
		QSKIP("Python is not installed");
	}
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QString audio = QDir(temporary.path()).filePath(QStringLiteral("clip.wav"));
	QFile file(audio);
	QVERIFY(file.open(QIODevice::WriteOnly));
	file.write(QByteArray(64, 'w'));
	file.close();

	deck::WorkerOptions options;
	options.m_python = python;
	options.m_scriptPath = fakeWorkerPath();
	options.m_model = QStringLiteral("small");
	options.m_language = QStringLiteral("en");
	options.m_timeoutMs = 10000;
	deck::WorkerAdapter adapter;
	adapter.setOptions(options);
	QSignalSpy errorSpy(&adapter, &deck::WorkerAdapter::workerError);

	TranscriptionOutcome outcome;
	startTranscription(adapter, QStringLiteral("req-1"), audio, QStringLiteral("Nova"), outcome);
	QTRY_VERIFY_WITH_TIMEOUT(outcome.m_done, 10000);
	QVERIFY2(outcome.m_ok, qPrintable(outcome.m_error));
	QVERIFY(outcome.m_result.m_text.contains(QStringLiteral("Fake transcript")));
	QVERIFY(outcome.m_result.m_text.contains(QStringLiteral("Nova")));
	QCOMPARE(outcome.m_result.m_language, QStringLiteral("en"));
	QCOMPARE(outcome.m_result.m_segments.size(), 1);
	QVERIFY(adapter.isProcessRunning());

	startTranscription(
		adapter, QStringLiteral("req-2"), audio, QStringLiteral("__ERROR__"), outcome
	);
	QTRY_VERIFY_WITH_TIMEOUT(outcome.m_done, 10000);
	QVERIFY(!outcome.m_ok);
	QVERIFY(outcome.m_error.contains(QStringLiteral("Offline model")));
	QVERIFY(adapter.isProcessRunning());

	startTranscription(
		adapter, QStringLiteral("req-3"), audio, QStringLiteral("__MALFORMED__"), outcome
	);
	QTRY_VERIFY_WITH_TIMEOUT(outcome.m_done, 10000);
	QVERIFY2(outcome.m_ok, qPrintable(outcome.m_error));
	QVERIFY(outcome.m_result.m_text.contains(QStringLiteral("__MALFORMED__")));
	QVERIFY(errorSpy.count() >= 1);

	startTranscription(
		adapter, QStringLiteral("req-4"), audio, QStringLiteral("__NO_SEGMENTS__"), outcome
	);
	QTRY_VERIFY_WITH_TIMEOUT(outcome.m_done, 10000);
	QVERIFY(!outcome.m_ok);
	QVERIFY(outcome.m_error.contains(QStringLiteral("Invalid transcription response")));

	startTranscription(
		adapter, QStringLiteral("req-5"), audio, QStringLiteral("__CRASH__"), outcome
	);
	QTRY_VERIFY_WITH_TIMEOUT(outcome.m_done, 10000);
	QVERIFY(!outcome.m_ok);
	QVERIFY(outcome.m_error.contains(QStringLiteral("exited (2)")));
	QVERIFY(outcome.m_error.contains(QStringLiteral("fake worker crash")));
	QVERIFY(!adapter.isProcessRunning());
	QCOMPARE(outcome.m_callbacks, 1);

	startTranscription(adapter, QStringLiteral("req-6"), audio, QStringLiteral("Retry"), outcome);
	QTRY_VERIFY_WITH_TIMEOUT(outcome.m_done, 10000);
	QVERIFY2(outcome.m_ok, qPrintable(outcome.m_error));
	QVERIFY(outcome.m_result.m_text.contains(QStringLiteral("Retry")));
	adapter.close();
	QVERIFY(!adapter.isProcessRunning());
}

void AudioTest::workerAdapterReportsMissingExecutable()
{
	deck::WorkerOptions options;
	options.m_python = QStringLiteral("definitely-not-a-real-python-executable-xyz");
	options.m_scriptPath = fakeWorkerPath();
	options.m_timeoutMs = 2000;
	deck::WorkerAdapter adapter;
	adapter.setOptions(options);
	TranscriptionOutcome outcome;
	startTranscription(
		adapter, QStringLiteral("missing"), QStringLiteral("clip.wav"), QString(), outcome
	);
	QTRY_VERIFY_WITH_TIMEOUT(outcome.m_done, 5000);
	QVERIFY(!outcome.m_ok);
	QVERIFY(outcome.m_error.contains(QStringLiteral("failed to start")));
	QVERIFY(!adapter.isProcessRunning());
}

void AudioTest::workerScriptPathResolvesWorkingBundledAndFallbackLocations()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QDir root(temporary.path());
	const QString working = root.filePath(QStringLiteral("working directory"));
	const QString application = root.filePath(QStringLiteral("app/bin"));
	const QString workingWorker = QDir(working).filePath(QStringLiteral("playtest/worker.py"));
	const QString applicationWorker =
		QDir(application).filePath(QStringLiteral("playtest/worker.py"));
	const QString bundledWorker =
		QDir(application).filePath(QStringLiteral("../share/playtest-deck/worker.py"));
	const auto writeMarker = [](const QString& path)
	{
		QDir().mkpath(QFileInfo(path).absolutePath());
		QFile file(path);
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write("worker");
	};
	QVERIFY(QDir().mkpath(working));
	QVERIFY(QDir().mkpath(application));
	const bool hadOverride = qEnvironmentVariableIsSet("PLAYTEST_WORKER");
	const QByteArray previousOverride = qgetenv("PLAYTEST_WORKER");
	const QString configured = root.filePath(QStringLiteral("explicit/worker.py"));
	qputenv("PLAYTEST_WORKER", configured.toUtf8());
	QCOMPARE(deck::WorkerAdapter::resolveScriptPath(application, working), configured);
	if (hadOverride)
	{
		qputenv("PLAYTEST_WORKER", previousOverride);
	}
	else
	{
		qunsetenv("PLAYTEST_WORKER");
	}

	QCOMPARE(
		deck::WorkerAdapter::resolveScriptPath(application, working),
		QFileInfo(workingWorker).absoluteFilePath()
	);
	writeMarker(workingWorker);
	QCOMPARE(
		deck::WorkerAdapter::resolveScriptPath(application, working),
		QFileInfo(workingWorker).absoluteFilePath()
	);
	QVERIFY(QFile::remove(workingWorker));
	writeMarker(applicationWorker);
	QCOMPARE(
		deck::WorkerAdapter::resolveScriptPath(application, working),
		QFileInfo(applicationWorker).absoluteFilePath()
	);
	QVERIFY(QFile::remove(applicationWorker));
	writeMarker(bundledWorker);
	QCOMPARE(
		deck::WorkerAdapter::resolveScriptPath(application, working),
		QFileInfo(bundledWorker).absoluteFilePath()
	);
	QVERIFY(QFile::remove(bundledWorker));
	QCOMPARE(
		deck::WorkerAdapter::resolveScriptPath(application, working),
		QFileInfo(workingWorker).absoluteFilePath()
	);
}

void AudioTest::transcriptionQueueSerializesOrdersAndRetries()
{
	deck::TranscriptionQueue queue;
	struct PendingRequest
	{
		QString m_id;
		QString m_audio;
		QString m_prompt;
		std::function<void(const deck::TranscriptResult&, const QString&)> m_done;
	};
	QList<PendingRequest> requests;
	int cancelled = 0;
	queue.setCanceller(
		[&cancelled]()
		{
			++cancelled;
		}
	);
	queue.setTranscriber(
		[&requests](
			const QString& jobId,
			const QString& audio,
			const QString& prompt,
			std::function<void(const deck::TranscriptResult&, const QString&)> done
		)
		{
			requests.append(PendingRequest{jobId, audio, prompt, std::move(done)});
		}
	);
	QSignalSpy startedSpy(&queue, &deck::TranscriptionQueue::jobStarted);
	QSignalSpy finishedSpy(&queue, &deck::TranscriptionQueue::jobFinished);
	QSignalSpy cancelledSpy(&queue, &deck::TranscriptionQueue::jobCancelled);

	deck::TranscriptionQueueJob first;
	first.m_jobId = QStringLiteral("job-a");
	first.m_audioPath = QStringLiteral("/a.wav");
	first.m_prompt = QStringLiteral("Nova");
	deck::TranscriptionQueueJob second;
	second.m_jobId = QStringLiteral("job-b");
	second.m_audioPath = QStringLiteral("/b.wav");
	queue.submit(first);
	queue.submit(second);
	queue.submit(first);
	QCOMPARE(requests.size(), 1);
	QCOMPARE(startedSpy.count(), 1);
	QCOMPARE(startedSpy.at(0).at(0).toString(), QStringLiteral("job-a"));
	QCOMPARE(requests.at(0).m_prompt, QStringLiteral("Nova"));
	QCOMPARE(queue.pendingCount(), 2);

	deck::TranscriptResult resultA;
	resultA.m_text = QStringLiteral("A");
	requests.at(0).m_done(resultA, QString());
	QCOMPARE(finishedSpy.count(), 1);
	QCOMPARE(finishedSpy.at(0).at(0).toString(), QStringLiteral("job-a"));
	QCOMPARE(requests.size(), 2);
	QCOMPARE(requests.at(1).m_id, QStringLiteral("job-b"));
	requests.at(0).m_done(resultA, QString());
	QCOMPARE(finishedSpy.count(), 1);

	deck::TranscriptResult resultB;
	resultB.m_text = QStringLiteral("B");
	requests.at(1).m_done(resultB, QString());
	QCOMPARE(finishedSpy.count(), 2);
	QVERIFY(!queue.isBusy());

	deck::TranscriptionQueueJob third;
	third.m_jobId = QStringLiteral("job-c");
	deck::TranscriptionQueueJob fourth;
	fourth.m_jobId = QStringLiteral("job-d");
	queue.submit(third);
	queue.submit(fourth);
	QCOMPARE(requests.size(), 3);
	queue.cancel(QStringLiteral("job-c"));
	QCOMPARE(cancelled, 1);
	QCOMPARE(cancelledSpy.count(), 1);
	QCOMPARE(requests.size(), 4);
	QCOMPARE(requests.at(3).m_id, QStringLiteral("job-d"));
	requests.at(2).m_done(resultA, QString());
	QCOMPARE(finishedSpy.count(), 2);
	requests.at(3).m_done(resultB, QString());
	QCOMPARE(finishedSpy.count(), 3);

	deck::TranscriptionQueueJob retry;
	retry.m_jobId = QStringLiteral("job-b");
	queue.submit(retry);
	QCOMPARE(requests.size(), 5);
	QCOMPARE(requests.at(4).m_id, QStringLiteral("job-b"));
	requests.at(4).m_done(resultB, QStringLiteral("Model unavailable"));
	QCOMPARE(finishedSpy.count(), 4);
	queue.retry(retry);
	QCOMPARE(requests.size(), 6);
	requests.at(5).m_done(resultB, QString());
	QCOMPARE(finishedSpy.count(), 5);
	QVERIFY(!queue.isBusy());
}

QTEST_MAIN(AudioTest)
