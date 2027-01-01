#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include "audiorecorder.hpp"
#include "audiotest.hpp"
#include "projectstore.hpp"
#include "speechruntime.hpp"
#include "speechsetup.hpp"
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

	void writeBytes(const QString& path, const QByteArray& bytes)
	{
		QDir().mkpath(QFileInfo(path).absolutePath());
		QFile file(path);
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write(bytes);
		file.close();
	}

	QString sha256Hex(const QByteArray& bytes)
	{
		return QString::fromLatin1(
			QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex()
		);
	}

	struct TinyModelFixture
	{
		QTemporaryDir m_temporary;
		QString m_sourceDirectory;
		QString m_cacheRoot;
		QString m_manifestPath;
		QByteArray m_firstBytes = QByteArrayLiteral("tiny-model-weights");
		QByteArray m_secondBytes = QByteArrayLiteral("{\"vocabulary\":[]}");

		bool write(const QString& name, const QByteArray& bytes)
		{
			const QString path = QDir(m_sourceDirectory).filePath(name);
			QDir().mkpath(m_sourceDirectory);
			QFile file(path);
			if (!file.open(QIODevice::WriteOnly))
			{
				return false;
			}
			file.write(bytes);
			file.close();
			return true;
		}

		bool writeManifest(qint64 downloadBytesOverride = 0, const QString& firstUrl = QString())
		{
			QJsonArray files;
			QJsonObject first;
			first.insert(QStringLiteral("path"), QStringLiteral("model.bin"));
			first.insert(
				QStringLiteral("url"),
				firstUrl.isEmpty()
					? QUrl::fromLocalFile(
						  QDir(m_sourceDirectory).filePath(QStringLiteral("model.bin"))
					  )
						  .toString()
					: firstUrl
			);
			first.insert(QStringLiteral("size"), m_firstBytes.size());
			first.insert(QStringLiteral("sha256"), sha256Hex(m_firstBytes));
			files.append(first);
			QJsonObject second;
			second.insert(QStringLiteral("path"), QStringLiteral("config.json"));
			second.insert(
				QStringLiteral("url"),
				QUrl::fromLocalFile(QDir(m_sourceDirectory).filePath(QStringLiteral("config.json")))
					.toString()
			);
			second.insert(QStringLiteral("size"), m_secondBytes.size());
			second.insert(QStringLiteral("sha256"), sha256Hex(m_secondBytes));
			files.append(second);
			QJsonObject model;
			model.insert(QStringLiteral("id"), QStringLiteral("small"));
			model.insert(QStringLiteral("displayName"), QStringLiteral("Tiny model"));
			model.insert(QStringLiteral("repository"), QStringLiteral("Example/tiny-model"));
			model.insert(QStringLiteral("revision"), QStringLiteral("rev-test"));
			const qint64 total = m_firstBytes.size() + m_secondBytes.size();
			model.insert(
				QStringLiteral("downloadBytes"),
				downloadBytesOverride > 0 ? downloadBytesOverride : total
			);
			model.insert(QStringLiteral("storageBytes"), total);
			model.insert(QStringLiteral("files"), files);
			QJsonObject manifest;
			manifest.insert(
				QStringLiteral("format"), QStringLiteral("playtest-deck-model-manifest")
			);
			manifest.insert(QStringLiteral("version"), 1);
			manifest.insert(QStringLiteral("models"), QJsonArray{model});
			QFile file(m_manifestPath);
			if (!file.open(QIODevice::WriteOnly))
			{
				return false;
			}
			file.write(QJsonDocument(manifest).toJson());
			file.close();
			return true;
		}

		bool prepare()
		{
			if (!m_temporary.isValid())
			{
				return false;
			}
			m_sourceDirectory = QDir(m_temporary.path()).filePath(QStringLiteral("source model"));
			m_cacheRoot = QDir(m_temporary.path()).filePath(QStringLiteral("cache root"));
			m_manifestPath = QDir(m_temporary.path()).filePath(QStringLiteral("manifest.json"));
			return write(QStringLiteral("model.bin"), m_firstBytes) &&
				write(QStringLiteral("config.json"), m_secondBytes) && writeManifest();
		}
	};

	QString tinyFixturePath(const QString& root)
	{
		const QString path = QDir(root).filePath(QStringLiteral("fixture with space.wav"));
		writeBytes(path, QByteArrayLiteral("fake wav"));
		return path;
	}
	struct ScopedEnvironment
	{
		explicit ScopedEnvironment(const char* name)
			: m_name(name), m_previous(qgetenv(name)), m_had(qEnvironmentVariableIsSet(name))
		{
		}
		~ScopedEnvironment()
		{
			if (m_had)
			{
				qputenv(m_name, m_previous);
			}
			else
			{
				qunsetenv(m_name);
			}
		}
		const char* m_name;
		QByteArray m_previous;
		bool m_had;
	};

	QString absoluteCleanPath(const QString& path)
	{
		return QDir::cleanPath(QFileInfo(path).absoluteFilePath());
	}

	struct DevelopmentLayoutFixture
	{
		QString m_sourceDirectory;
		QString m_buildDirectory;
		QString m_applicationDirectory;
		QString m_shareDirectory;
		QString m_runtimeRoot;

		void create(const QString& rootPath, bool nestedExecutable)
		{
			m_sourceDirectory = QDir(rootPath).filePath(QStringLiteral("source checkout"));
			m_buildDirectory = QDir(rootPath).filePath(QStringLiteral("build tree"));
			m_applicationDirectory =
				QDir(m_buildDirectory)
					.filePath(
						nestedExecutable ? QStringLiteral("native/Debug") : QStringLiteral("native")
					);
			m_shareDirectory =
				QDir(m_buildDirectory).filePath(QStringLiteral("share/playtest-deck"));
			m_runtimeRoot = QDir(m_buildDirectory).filePath(QStringLiteral("worker-runtime"));
			QDir().mkpath(m_applicationDirectory);
			writeMarker();
			stageAssets();
		}

		void writeMarker()
		{
			QJsonObject marker;
			marker.insert(
				QStringLiteral("format"), QStringLiteral("playtest-deck-development-layout")
			);
			marker.insert(QStringLiteral("version"), 1);
			marker.insert(QStringLiteral("sourceDirectory"), m_sourceDirectory);
			marker.insert(QStringLiteral("buildDirectory"), m_buildDirectory);
			marker.insert(QStringLiteral("runtimeDirectory"), m_runtimeRoot);
			writeBytes(
				QDir(m_shareDirectory).filePath(QStringLiteral("development-layout.json")),
				QJsonDocument(marker).toJson()
			);
		}

		void stageAssets()
		{
			writeBytes(QDir(m_shareDirectory).filePath(QStringLiteral("worker.py")), "worker");
			writeBytes(
				QDir(m_shareDirectory).filePath(QStringLiteral("model-manifest.json")), "{}"
			);
			writeBytes(
				QDir(m_shareDirectory)
					.filePath(QStringLiteral("fixtures/speech/transcription-check.wav")),
				"wav"
			);
		}

		void writePrivateRuntime(const QString& version)
		{
			writeBytes(
				QDir(m_runtimeRoot)
					.filePath(
#ifdef Q_OS_WIN
						QStringLiteral("python.exe")
#else
						QStringLiteral("bin/python")
#endif
					),
				"stub-python"
			);
			writeBytes(QDir(m_runtimeRoot).filePath(QStringLiteral("worker.py")), "worker");
			QJsonObject manifest;
			manifest.insert(
				QStringLiteral("format"), QStringLiteral("playtest-deck-worker-runtime")
			);
			manifest.insert(QStringLiteral("version"), version);
			writeBytes(
				QDir(m_runtimeRoot).filePath(QStringLiteral("runtime.json")),
				QJsonDocument(manifest).toJson()
			);
		}

		void writeRepositoryVenv()
		{
			const QString venvRoot =
				QDir(m_sourceDirectory).filePath(QStringLiteral("worker/.venv"));
			writeBytes(
				QDir(venvRoot).filePath(
#ifdef Q_OS_WIN
					QStringLiteral("Scripts/python.exe")
#else
					QStringLiteral("bin/python")
#endif
				),
				"stub-python"
			);
			writeBytes(
				QDir(m_sourceDirectory).filePath(QStringLiteral("worker/worker.py")), "worker"
			);
		}

		QString stagedWorkerScript() const
		{
			return QDir(m_shareDirectory).filePath(QStringLiteral("worker.py"));
		}

		QString stagedManifest() const
		{
			return QDir(m_shareDirectory).filePath(QStringLiteral("model-manifest.json"));
		}

		QString stagedFixture() const
		{
			return QDir(m_shareDirectory)
				.filePath(QStringLiteral("fixtures/speech/transcription-check.wav"));
		}

		QString privatePython() const
		{
			return QDir(m_runtimeRoot)
				.filePath(
#ifdef Q_OS_WIN
					QStringLiteral("python.exe")
#else
					QStringLiteral("bin/python")
#endif
				);
		}

		QString privateWorker() const
		{
			return QDir(m_runtimeRoot).filePath(QStringLiteral("worker.py"));
		}
	};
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
	ScopedEnvironment workerOverride("PLAYTEST_WORKER");
	ScopedEnvironment pythonOverride("PLAYTEST_WORKER_PYTHON");
	ScopedEnvironment developerMode("PLAYTEST_DEVELOPER_MODE");
	ScopedEnvironment manifestOverride("PLAYTEST_MODEL_MANIFEST");
	qunsetenv("PLAYTEST_WORKER");
	qunsetenv("PLAYTEST_WORKER_PYTHON");
	qunsetenv("PLAYTEST_DEVELOPER_MODE");
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QDir root(temporary.path());
	const QString working = root.filePath(QStringLiteral("working directory"));
	const QString application = root.filePath(QStringLiteral("app/bin"));
	const QString workingWorker = QDir(working).filePath(QStringLiteral("worker/worker.py"));
	const QString workingPython = QDir(working).filePath(
#ifdef Q_OS_WIN
		QStringLiteral("worker/.venv/Scripts/python.exe")
#else
		QStringLiteral("worker/.venv/bin/python")
#endif
	);
	const QString runtimeRoot =
		root.filePath(QStringLiteral("app/share/playtest-deck/worker-runtime"));
	const QString runtimePython = QDir(runtimeRoot)
									  .filePath(
#ifdef Q_OS_WIN
										  QStringLiteral("python.exe")
#else
										  QStringLiteral("bin/python")
#endif
									  );
	const QString runtimeWorker = QDir(runtimeRoot).filePath(QStringLiteral("worker.py"));
	QVERIFY(QDir().mkpath(working));
	QVERIFY(QDir().mkpath(application));
	writeBytes(workingWorker, "decoy");
	writeBytes(workingPython, "decoy-python");

	QVERIFY(deck::WorkerAdapter::resolveScriptPath(application, working).isEmpty());
	qputenv("PLAYTEST_DEVELOPER_MODE", "1");
	QCOMPARE(
		deck::WorkerAdapter::resolveScriptPath(application, working),
		QFileInfo(workingWorker).absoluteFilePath()
	);
	deck::SpeechRuntimeOptions options;
	options.m_applicationDirectory = application;
	options.m_workingDirectory = working;
	deck::SpeechRuntime developer = deck::SpeechRuntimeResolver::resolve(options);
	QCOMPARE(developer.m_state, deck::SpeechRuntime::State::Developer);
	QCOMPARE(developer.m_python, QFileInfo(workingPython).absoluteFilePath());
	qunsetenv("PLAYTEST_DEVELOPER_MODE");

	writeBytes(runtimePython, "stub");
	writeBytes(runtimeWorker, "worker");
	writeBytes(
		QDir(runtimeRoot).filePath(QStringLiteral("runtime.json")), "{\"version\":\"test-1\"}"
	);
	deck::SpeechRuntime installed = deck::SpeechRuntimeResolver::resolve(options);
	QCOMPARE(installed.m_state, deck::SpeechRuntime::State::Installed);
	QCOMPARE(installed.m_version, QStringLiteral("test-1"));
	QCOMPARE(installed.m_script, QFileInfo(runtimeWorker).absoluteFilePath());
	QCOMPARE(
		deck::WorkerAdapter::resolveScriptPath(application, working),
		QFileInfo(runtimeWorker).absoluteFilePath()
	);

	const QString explicitScript = root.filePath(QStringLiteral("explicit/worker.py"));
	writeBytes(explicitScript, "worker");
	qputenv("PLAYTEST_WORKER", explicitScript.toUtf8());
	const QString python = pythonExecutable();
	if (!python.isEmpty())
	{
		qputenv("PLAYTEST_WORKER_PYTHON", python.toUtf8());
	}
	deck::SpeechRuntime overrideRuntime = deck::SpeechRuntimeResolver::resolve(options);
	QCOMPARE(overrideRuntime.m_state, deck::SpeechRuntime::State::Developer);
	QCOMPARE(overrideRuntime.m_script, QFileInfo(explicitScript).absoluteFilePath());
	QCOMPARE(
		deck::WorkerAdapter::resolveScriptPath(application, working),
		QFileInfo(explicitScript).absoluteFilePath()
	);
}

void AudioTest::speechRuntimeResolutionIgnoresDecoyWorkingDirectories()
{
	ScopedEnvironment workerOverride("PLAYTEST_WORKER");
	ScopedEnvironment pythonOverride("PLAYTEST_WORKER_PYTHON");
	ScopedEnvironment developerMode("PLAYTEST_DEVELOPER_MODE");
	qunsetenv("PLAYTEST_WORKER");
	qunsetenv("PLAYTEST_WORKER_PYTHON");
	qunsetenv("PLAYTEST_DEVELOPER_MODE");
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QDir root(temporary.path());
	const QString working = root.filePath(QStringLiteral("decoy working directory"));
	const QString application = root.filePath(QStringLiteral("install/bin"));
	const QString decoyWorker = QDir(working).filePath(QStringLiteral("worker/worker.py"));
	const QString decoyPython = QDir(working).filePath(
#ifdef Q_OS_WIN
		QStringLiteral("worker/.venv/Scripts/python.exe")
#else
		QStringLiteral("worker/.venv/bin/python")
#endif
	);
	writeBytes(decoyWorker, "decoy");
	writeBytes(decoyPython, "decoy-python");
	QDir().mkpath(application);
	deck::SpeechRuntimeOptions options;
	options.m_applicationDirectory = application;
	options.m_workingDirectory = working;
	deck::SpeechRuntime missing = deck::SpeechRuntimeResolver::resolve(options);
	QCOMPARE(missing.m_state, deck::SpeechRuntime::State::Missing);
	QVERIFY(missing.m_python.isEmpty());
	QVERIFY(missing.m_script.isEmpty());
	QVERIFY(missing.m_error.contains(QStringLiteral("not installed")));

	const QString legacyPython =
#ifdef Q_OS_WIN
		QDir(deck::ProjectStore::defaultWorkerVenvDirectory())
			.filePath(QStringLiteral("Scripts/python.exe"));
#else
		QDir(deck::ProjectStore::defaultWorkerVenvDirectory())
			.filePath(QStringLiteral("bin/python"));
#endif
	if (!QFileInfo::exists(legacyPython))
	{
		options.m_configuredPython = legacyPython;
		deck::SpeechRuntime legacy = deck::SpeechRuntimeResolver::resolve(options);
		QCOMPARE(legacy.m_state, deck::SpeechRuntime::State::Missing);
		QVERIFY(legacy.m_legacyAutoPath);
		QVERIFY(legacy.m_error.contains(QStringLiteral("worker-venv")));
	}

	const QString customMissing = root.filePath(QStringLiteral("custom/python"));
	options.m_configuredPython = customMissing;
	qputenv("PLAYTEST_DEVELOPER_MODE", "1");
	deck::SpeechRuntime custom = deck::SpeechRuntimeResolver::resolve(options);
	QCOMPARE(custom.m_state, deck::SpeechRuntime::State::Missing);
	QVERIFY(!custom.m_legacyAutoPath);
	QVERIFY(custom.m_error.contains(QStringLiteral("Configured worker Python")));
	QVERIFY(custom.m_script.isEmpty());
}

void AudioTest::developmentRuntimeReusesStagedAssetsAndPrivateRuntime()
{
	ScopedEnvironment workerOverride("PLAYTEST_WORKER");
	ScopedEnvironment pythonOverride("PLAYTEST_WORKER_PYTHON");
	ScopedEnvironment developerMode("PLAYTEST_DEVELOPER_MODE");
	ScopedEnvironment manifestOverride("PLAYTEST_MODEL_MANIFEST");
	ScopedEnvironment fixtureOverride("PLAYTEST_SPEECH_FIXTURE");
	qunsetenv("PLAYTEST_WORKER");
	qunsetenv("PLAYTEST_WORKER_PYTHON");
	qunsetenv("PLAYTEST_DEVELOPER_MODE");
	qunsetenv("PLAYTEST_MODEL_MANIFEST");
	qunsetenv("PLAYTEST_SPEECH_FIXTURE");
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	DevelopmentLayoutFixture fixture;
	fixture.create(temporary.path(), true);
	fixture.writePrivateRuntime(QStringLiteral("dev-runtime-1"));
	const QDir root(temporary.path());
	const QString unrelated = root.filePath(QStringLiteral("unrelated working directory"));
	writeBytes(QDir(unrelated).filePath(QStringLiteral("worker/worker.py")), "decoy worker");
	writeBytes(
		QDir(unrelated).filePath(
#ifdef Q_OS_WIN
			QStringLiteral("worker/.venv/Scripts/python.exe")
#else
			QStringLiteral("worker/.venv/bin/python")
#endif
		),
		"decoy python"
	);

	deck::SpeechRuntimeOptions options;
	options.m_applicationDirectory = fixture.m_applicationDirectory;
	options.m_workingDirectory = unrelated;
	const deck::SpeechRuntime runtime = deck::SpeechRuntimeResolver::resolve(options);
	QVERIFY2(runtime.isValid(), qPrintable(runtime.m_error));
	QCOMPARE(runtime.m_state, deck::SpeechRuntime::State::Developer);
	QCOMPARE(runtime.m_discoveryMethod, QStringLiteral("development-private-runtime"));
	QCOMPARE(runtime.m_python, absoluteCleanPath(fixture.privatePython()));
	QCOMPARE(runtime.m_script, absoluteCleanPath(fixture.privateWorker()));
	QCOMPARE(runtime.m_root, absoluteCleanPath(fixture.m_runtimeRoot));
	QCOMPARE(runtime.m_version, QStringLiteral("dev-runtime-1"));
	QVERIFY(runtime.m_missingComponents.isEmpty());
	QVERIFY(runtime.m_recoveryCommand.isEmpty());
	QCOMPARE(
		deck::WorkerAdapter::resolveScriptPath(fixture.m_applicationDirectory, unrelated),
		absoluteCleanPath(fixture.privateWorker())
	);

	const deck::SpeechLayout layout =
		deck::SpeechRuntimeResolver::layout(fixture.m_applicationDirectory);
	QVERIFY(layout.m_development);
	QCOMPARE(layout.m_shareRoot, absoluteCleanPath(fixture.m_shareDirectory));
	QCOMPARE(layout.m_buildDirectory, absoluteCleanPath(fixture.m_buildDirectory));
	QCOMPARE(
		deck::SpeechModelManager::defaultManifestPath(fixture.m_applicationDirectory),
		absoluteCleanPath(fixture.stagedManifest())
	);
	QCOMPARE(
		deck::SpeechRuntimeResolver::defaultSpeechFixturePath(fixture.m_applicationDirectory),
		absoluteCleanPath(fixture.stagedFixture())
	);
}

void AudioTest::developmentRuntimeFallsBackToRepositoryVenv()
{
	ScopedEnvironment workerOverride("PLAYTEST_WORKER");
	ScopedEnvironment pythonOverride("PLAYTEST_WORKER_PYTHON");
	ScopedEnvironment developerMode("PLAYTEST_DEVELOPER_MODE");
	ScopedEnvironment manifestOverride("PLAYTEST_MODEL_MANIFEST");
	ScopedEnvironment fixtureOverride("PLAYTEST_SPEECH_FIXTURE");
	qunsetenv("PLAYTEST_WORKER");
	qunsetenv("PLAYTEST_WORKER_PYTHON");
	qunsetenv("PLAYTEST_DEVELOPER_MODE");
	qunsetenv("PLAYTEST_MODEL_MANIFEST");
	qunsetenv("PLAYTEST_SPEECH_FIXTURE");
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	DevelopmentLayoutFixture fixture;
	fixture.create(temporary.path(), false);
	fixture.writeRepositoryVenv();

	deck::SpeechRuntimeOptions options;
	options.m_applicationDirectory = fixture.m_applicationDirectory;
	options.m_workingDirectory =
		QDir(temporary.path()).filePath(QStringLiteral("unrelated working directory"));
	const deck::SpeechRuntime runtime = deck::SpeechRuntimeResolver::resolve(options);
	QVERIFY2(runtime.isValid(), qPrintable(runtime.m_error));
	QCOMPARE(runtime.m_state, deck::SpeechRuntime::State::Developer);
	QCOMPARE(runtime.m_discoveryMethod, QStringLiteral("development-venv"));
	const QString venvPython = QDir(fixture.m_sourceDirectory)
								   .filePath(
#ifdef Q_OS_WIN
									   QStringLiteral("worker/.venv/Scripts/python.exe")
#else
									   QStringLiteral("worker/.venv/bin/python")
#endif
								   );
	QCOMPARE(runtime.m_python, absoluteCleanPath(venvPython));
	QCOMPARE(runtime.m_script, absoluteCleanPath(fixture.stagedWorkerScript()));
	QVERIFY(runtime.m_missingComponents.isEmpty());
	QVERIFY(runtime.m_recoveryCommand.isEmpty());
}

void AudioTest::developmentRuntimeReportsMissingAssetsAndRecoveryCommand()
{
	ScopedEnvironment workerOverride("PLAYTEST_WORKER");
	ScopedEnvironment pythonOverride("PLAYTEST_WORKER_PYTHON");
	ScopedEnvironment developerMode("PLAYTEST_DEVELOPER_MODE");
	qunsetenv("PLAYTEST_WORKER");
	qunsetenv("PLAYTEST_WORKER_PYTHON");
	qunsetenv("PLAYTEST_DEVELOPER_MODE");
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	DevelopmentLayoutFixture fixture;
	fixture.create(temporary.path(), true);
	QVERIFY(QFile::remove(fixture.stagedWorkerScript()));
	QVERIFY(QFile::remove(fixture.stagedManifest()));
	QVERIFY(QFile::remove(fixture.stagedFixture()));

	deck::SpeechRuntimeOptions options;
	options.m_applicationDirectory = fixture.m_applicationDirectory;
	options.m_workingDirectory =
		QDir(temporary.path()).filePath(QStringLiteral("unrelated working directory"));
	const deck::SpeechRuntime missing = deck::SpeechRuntimeResolver::resolve(options);
	QVERIFY(!missing.isValid());
	QCOMPARE(missing.m_state, deck::SpeechRuntime::State::Missing);
	QCOMPARE(missing.m_discoveryMethod, QStringLiteral("development-layout"));
	QVERIFY(missing.m_missingComponents.contains(QStringLiteral("worker runtime")));
	QVERIFY(missing.m_missingComponents.contains(QStringLiteral("worker script")));
	QVERIFY(missing.m_missingComponents.contains(QStringLiteral("model manifest")));
	QVERIFY(missing.m_missingComponents.contains(QStringLiteral("speech fixture")));
	QVERIFY(missing.m_recoveryCommand.contains(QStringLiteral("cmake --build")));
	QVERIFY(missing.m_recoveryCommand.contains(QStringLiteral("setup-development-runtime")));
	QVERIFY(missing.m_recoveryCommand.contains(
		QDir::toNativeSeparators(absoluteCleanPath(fixture.m_buildDirectory))
	));
	QVERIFY(missing.m_error.contains(QStringLiteral("Missing components")));

	fixture.writePrivateRuntime(QStringLiteral("dev-runtime-2"));
	const deck::SpeechRuntime partial = deck::SpeechRuntimeResolver::resolve(options);
	QVERIFY2(partial.isValid(), qPrintable(partial.m_error));
	QCOMPARE(partial.m_state, deck::SpeechRuntime::State::Developer);
	QCOMPARE(partial.m_discoveryMethod, QStringLiteral("development-private-runtime"));
	QCOMPARE(partial.m_missingComponents.size(), 3);
	QVERIFY(partial.m_missingComponents.contains(QStringLiteral("worker script")));
	QVERIFY(partial.m_missingComponents.contains(QStringLiteral("model manifest")));
	QVERIFY(partial.m_missingComponents.contains(QStringLiteral("speech fixture")));
	QVERIFY(!partial.m_missingComponents.contains(QStringLiteral("worker runtime")));
	QVERIFY(partial.m_recoveryCommand.contains(QStringLiteral("setup-development-runtime")));
	QVERIFY(partial.m_error.contains(QStringLiteral("model manifest")));

	fixture.stageAssets();
	const deck::SpeechRuntime recovered = deck::SpeechRuntimeResolver::resolve(options);
	QVERIFY2(recovered.isValid(), qPrintable(recovered.m_error));
	QVERIFY(recovered.m_missingComponents.isEmpty());
	QVERIFY(recovered.m_recoveryCommand.isEmpty());
	QVERIFY(recovered.m_error.isEmpty());

	QVERIFY(QDir(fixture.m_shareDirectory).removeRecursively());
	QVERIFY(QDir(fixture.m_runtimeRoot).removeRecursively());
	writeBytes(
		QDir(fixture.m_buildDirectory)
			.filePath(QStringLiteral("native/playtest-deck-manifest.json")),
		"{}"
	);
	writeBytes(
		QDir(fixture.m_buildDirectory).filePath(QStringLiteral("CMakeCache.txt")),
		QStringLiteral("CMAKE_HOME_DIRECTORY:INTERNAL=%1\nCMAKE_PROJECT_NAME:STATIC=PlaytestDeck\n")
			.arg(fixture.m_sourceDirectory)
			.toUtf8()
	);
	const deck::SpeechRuntime missingWithoutAssets = deck::SpeechRuntimeResolver::resolve(options);
	QVERIFY(!missingWithoutAssets.isValid());
	QCOMPARE(missingWithoutAssets.m_state, deck::SpeechRuntime::State::Missing);
	QCOMPARE(missingWithoutAssets.m_missingComponents.size(), 4);
	QVERIFY(missingWithoutAssets.m_missingComponents.contains(QStringLiteral("worker runtime")));
	QVERIFY(missingWithoutAssets.m_missingComponents.contains(QStringLiteral("worker script")));
	QVERIFY(missingWithoutAssets.m_missingComponents.contains(QStringLiteral("model manifest")));
	QVERIFY(missingWithoutAssets.m_missingComponents.contains(QStringLiteral("speech fixture")));
	QVERIFY(
		missingWithoutAssets.m_recoveryCommand.contains(QStringLiteral("setup-development-runtime"))
	);
}

void AudioTest::packagedRuntimeTakesPrecedenceOverDevelopmentLayout()
{
	ScopedEnvironment workerOverride("PLAYTEST_WORKER");
	ScopedEnvironment pythonOverride("PLAYTEST_WORKER_PYTHON");
	ScopedEnvironment developerMode("PLAYTEST_DEVELOPER_MODE");
	ScopedEnvironment manifestOverride("PLAYTEST_MODEL_MANIFEST");
	ScopedEnvironment fixtureOverride("PLAYTEST_SPEECH_FIXTURE");
	qunsetenv("PLAYTEST_WORKER");
	qunsetenv("PLAYTEST_WORKER_PYTHON");
	qunsetenv("PLAYTEST_DEVELOPER_MODE");
	qunsetenv("PLAYTEST_MODEL_MANIFEST");
	qunsetenv("PLAYTEST_SPEECH_FIXTURE");
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	DevelopmentLayoutFixture fixture;
	fixture.create(temporary.path(), false);
	fixture.writePrivateRuntime(QStringLiteral("dev-runtime-3"));

	const QString appDir =
		QDir(fixture.m_buildDirectory).filePath(QStringLiteral("package/windows/bin"));
	const QString packageShare =
		QDir(fixture.m_buildDirectory)
			.filePath(QStringLiteral("package/windows/share/playtest-deck"));
	const QString packageRuntime = QDir(packageShare).filePath(QStringLiteral("worker-runtime"));
	writeBytes(QDir(packageShare).filePath(QStringLiteral("manifest.json")), "{}");
	writeBytes(
		QDir(packageRuntime)
			.filePath(
#ifdef Q_OS_WIN
				QStringLiteral("python.exe")
#else
				QStringLiteral("bin/python")
#endif
			),
		"packaged-python"
	);
	writeBytes(QDir(packageRuntime).filePath(QStringLiteral("worker.py")), "packaged-worker");
	writeBytes(
		QDir(packageRuntime).filePath(QStringLiteral("runtime.json")),
		QByteArrayLiteral("{\"version\":\"packaged-7\"}")
	);
	writeBytes(QDir(packageShare).filePath(QStringLiteral("model-manifest.json")), "{}");
	writeBytes(
		QDir(packageShare).filePath(QStringLiteral("fixtures/speech/transcription-check.wav")),
		"wav"
	);
	QDir().mkpath(appDir);

	deck::SpeechRuntimeOptions options;
	options.m_applicationDirectory = appDir;
	options.m_workingDirectory =
		QDir(temporary.path()).filePath(QStringLiteral("unrelated working directory"));
	const deck::SpeechRuntime runtime = deck::SpeechRuntimeResolver::resolve(options);
	QVERIFY2(runtime.isValid(), qPrintable(runtime.m_error));
	QCOMPARE(runtime.m_state, deck::SpeechRuntime::State::Installed);
	QCOMPARE(runtime.m_discoveryMethod, QStringLiteral("packaged"));
	QCOMPARE(runtime.m_version, QStringLiteral("packaged-7"));
	QCOMPARE(runtime.m_root, absoluteCleanPath(packageRuntime));
	QVERIFY(runtime.m_python.startsWith(absoluteCleanPath(packageRuntime)));
	QCOMPARE(
		runtime.m_script,
		absoluteCleanPath(QDir(packageRuntime).filePath(QStringLiteral("worker.py")))
	);
	QVERIFY(runtime.m_missingComponents.isEmpty());
	QVERIFY(runtime.m_recoveryCommand.isEmpty());

	const deck::SpeechLayout layout = deck::SpeechRuntimeResolver::layout(appDir);
	QVERIFY(!layout.m_development);
	QCOMPARE(
		deck::SpeechModelManager::defaultManifestPath(appDir),
		absoluteCleanPath(QDir(packageShare).filePath(QStringLiteral("model-manifest.json")))
	);
	QCOMPARE(
		deck::SpeechRuntimeResolver::defaultSpeechFixturePath(appDir),
		absoluteCleanPath(
			QDir(packageShare).filePath(QStringLiteral("fixtures/speech/transcription-check.wav"))
		)
	);
}

void AudioTest::speechModelManagerInstallsVerifiesImportsAndRejectsDamagedFiles()
{
	TinyModelFixture fixture;
	QVERIFY(fixture.prepare());
	deck::SpeechModelManager manager(fixture.m_cacheRoot, fixture.m_manifestPath);
	QCOMPARE(manager.models().size(), 1);
	QVERIFY(manager.model(QStringLiteral("small")).has_value());
	deck::SpeechModelStatus initial = manager.status(QStringLiteral("small"));
	QCOMPARE(initial.m_state, deck::SpeechModelStatus::State::Missing);
	QVERIFY(!manager.verifyModel(QStringLiteral("small")));

	QSignalSpy finishedSpy(&manager, &deck::SpeechModelManager::installFinished);
	QSignalSpy progressSpy(&manager, &deck::SpeechModelManager::installProgress);
	bool done = false;
	bool installOk = false;
	QString installError;
	manager.install(
		QStringLiteral("small"),
		[&done, &installOk, &installError](bool ok, const QString& error)
		{
			done = true;
			installOk = ok;
			installError = error;
		}
	);
	QTRY_VERIFY_WITH_TIMEOUT(done, 5000);
	QVERIFY2(installOk, qPrintable(installError));
	QCOMPARE(finishedSpy.count(), 1);
	QVERIFY(progressSpy.count() >= 1);
	deck::SpeechModelStatus present = manager.status(QStringLiteral("small"));
	QCOMPARE(present.m_state, deck::SpeechModelStatus::State::Present);
	QVERIFY2(manager.verifyModel(QStringLiteral("small")), qPrintable(present.m_error));
	const QString modelPath = QDir(present.m_directory).filePath(QStringLiteral("model.bin"));
	QVERIFY(QFileInfo::exists(modelPath));

	writeBytes(modelPath, QByteArrayLiteral("damaged"));
	deck::SpeechModelStatus damaged = manager.status(QStringLiteral("small"));
	QCOMPARE(damaged.m_state, deck::SpeechModelStatus::State::Invalid);
	QVERIFY(damaged.m_error.contains(QStringLiteral("size mismatch")));
	QString verifyError;
	QVERIFY(!manager.verifyModel(QStringLiteral("small"), &verifyError));
	QVERIFY(!verifyError.isEmpty());

	QString importError;
	QVERIFY2(
		manager.importLocalFolder(QStringLiteral("small"), fixture.m_sourceDirectory, &importError),
		qPrintable(importError)
	);
	QCOMPARE(
		manager.status(QStringLiteral("small")).m_state, deck::SpeechModelStatus::State::Present
	);
	QVERIFY(manager.verifyModel(QStringLiteral("small")));

	const QString legacyRoot =
		QDir(fixture.m_temporary.path()).filePath(QStringLiteral("legacy cache"));
	writeBytes(QDir(legacyRoot).filePath(QStringLiteral("small/model.bin")), fixture.m_firstBytes);
	writeBytes(
		QDir(legacyRoot).filePath(QStringLiteral("small/config.json")), fixture.m_secondBytes
	);
	deck::SpeechModelManager legacyManager(legacyRoot, fixture.m_manifestPath);
	deck::SpeechModelStatus reused = legacyManager.status(QStringLiteral("small"));
	QCOMPARE(reused.m_state, deck::SpeechModelStatus::State::Present);
	QVERIFY(reused.m_reusedCache);
	QVERIFY(legacyManager.verifyModel(QStringLiteral("small")));

	const QString cancelCache =
		QDir(fixture.m_temporary.path()).filePath(QStringLiteral("cancel cache"));
	deck::SpeechModelManager cancelManager(cancelCache, fixture.m_manifestPath);
	bool cancelDone = false;
	QString cancelError;
	cancelManager.install(
		QStringLiteral("small"),
		[&cancelDone, &cancelError](bool ok, const QString& error)
		{
			cancelDone = true;
			cancelError = ok ? QString() : error;
		}
	);
	cancelManager.cancel();
	QTRY_VERIFY_WITH_TIMEOUT(cancelDone, 5000);
	QVERIFY(cancelError.contains(QStringLiteral("cancel"), Qt::CaseInsensitive));
	QCOMPARE(
		cancelManager.status(QStringLiteral("small")).m_state,
		deck::SpeechModelStatus::State::Missing
	);

	QVERIFY(QFile::remove(QDir(fixture.m_sourceDirectory).filePath(QStringLiteral("model.bin"))));
	bool failDone = false;
	QString failError;
	manager.install(
		QStringLiteral("small"),
		[&failDone, &failError](bool ok, const QString& error)
		{
			failDone = true;
			failError = ok ? QString() : error;
		}
	);
	QTRY_VERIFY_WITH_TIMEOUT(failDone, 5000);
	QVERIFY(!failError.isEmpty());
	QVERIFY(failError.contains(QStringLiteral("Could not read model file")));
	QCOMPARE(
		manager.status(QStringLiteral("small")).m_state, deck::SpeechModelStatus::State::Present
	);
	QVERIFY(manager.verifyModel(QStringLiteral("small")));

	writeBytes(
		QDir(fixture.m_sourceDirectory).filePath(QStringLiteral("model.bin")), fixture.m_firstBytes
	);
	QVERIFY(fixture.writeManifest(1000000000000000LL));
	const QString diskCache =
		QDir(fixture.m_temporary.path()).filePath(QStringLiteral("disk cache"));
	deck::SpeechModelManager diskManager(diskCache, fixture.m_manifestPath);
	bool diskDone = false;
	QString diskError;
	diskManager.install(
		QStringLiteral("small"),
		[&diskDone, &diskError](bool ok, const QString& error)
		{
			diskDone = true;
			diskError = ok ? QString() : error;
		}
	);
	QTRY_VERIFY_WITH_TIMEOUT(diskDone, 5000);
	QVERIFY(diskError.contains(QStringLiteral("Not enough disk space")));
	QCOMPARE(
		diskManager.status(QStringLiteral("small")).m_state, deck::SpeechModelStatus::State::Missing
	);
}

void AudioTest::speechModelManagerReportsNetworkAndCacheFailures()
{
	TinyModelFixture fixture;
	QVERIFY(fixture.prepare());
	QVERIFY(fixture.writeManifest(0, QStringLiteral("http://127.0.0.1:9/model.bin")));
	deck::SpeechModelManager networkManager(fixture.m_cacheRoot, fixture.m_manifestPath);
	bool done = false;
	QString error;
	networkManager.install(
		QStringLiteral("small"),
		[&done, &error](bool ok, const QString& message)
		{
			done = true;
			error = ok ? QString() : message;
		}
	);
	QTRY_VERIFY_WITH_TIMEOUT(done, 10000);
	QVERIFY(error.contains(QStringLiteral("Download failed")));
	QCOMPARE(
		networkManager.status(QStringLiteral("small")).m_state,
		deck::SpeechModelStatus::State::Missing
	);

	QVERIFY(fixture.writeManifest());
	const QString blockedRoot =
		QDir(fixture.m_temporary.path()).filePath(QStringLiteral("blocked cache"));
	writeBytes(blockedRoot, QByteArrayLiteral("not a directory"));
	deck::SpeechModelManager blockedManager(blockedRoot, fixture.m_manifestPath);
	bool blockedDone = false;
	QString blockedError;
	blockedManager.install(
		QStringLiteral("small"),
		[&blockedDone, &blockedError](bool ok, const QString& message)
		{
			blockedDone = true;
			blockedError = ok ? QString() : message;
		}
	);
	QTRY_VERIFY_WITH_TIMEOUT(blockedDone, 10000);
	QVERIFY(blockedError.contains(QStringLiteral("staging")));
	QCOMPARE(
		blockedManager.status(QStringLiteral("small")).m_state,
		deck::SpeechModelStatus::State::Missing
	);
}

void AudioTest::speechSetupControllerRestoresDamagedModel()
{
	ScopedEnvironment workerOverride("PLAYTEST_WORKER");
	ScopedEnvironment pythonOverride("PLAYTEST_WORKER_PYTHON");
	ScopedEnvironment developerMode("PLAYTEST_DEVELOPER_MODE");
	ScopedEnvironment probeFailure("FAKE_WORKER_PROBE_FAIL");
	qunsetenv("PLAYTEST_DEVELOPER_MODE");
	qunsetenv("FAKE_WORKER_PROBE_FAIL");
	const QString python = pythonExecutable();
	if (python.isEmpty())
	{
		QSKIP("Python is not installed");
	}
	qputenv("PLAYTEST_WORKER_PYTHON", python.toUtf8());
	qputenv("PLAYTEST_WORKER", fakeWorkerPath().toUtf8());
	TinyModelFixture fixture;
	QVERIFY(fixture.prepare());
	const QDir root(fixture.m_temporary.path());
	const QString configPath = root.filePath(QStringLiteral("config.json"));
	QJsonObject project;
	project.insert(QStringLiteral("label"), QStringLiteral("Demo"));
	QJsonObject projects;
	projects.insert(QStringLiteral("demo"), project);
	QJsonObject whisper;
	whisper.insert(QStringLiteral("model"), QStringLiteral("small"));
	whisper.insert(QStringLiteral("device"), QStringLiteral("cpu"));
	whisper.insert(QStringLiteral("computeType"), QStringLiteral("int8"));
	whisper.insert(QStringLiteral("language"), QStringLiteral("en"));
	whisper.insert(QStringLiteral("cpuThreads"), 2);
	QJsonObject config;
	config.insert(QStringLiteral("outputDir"), QStringLiteral("sessions"));
	config.insert(QStringLiteral("projects"), projects);
	config.insert(QStringLiteral("whisper"), whisper);
	writeBytes(configPath, QJsonDocument(config).toJson());
	deck::ProjectStore store;
	QString error;
	QVERIFY2(store.load(configPath, &error), qPrintable(error));

	const QString cachedModelPath =
		QDir(fixture.m_cacheRoot).filePath(QStringLiteral("small-rev-test"));
	writeBytes(QDir(cachedModelPath).filePath(QStringLiteral("model.bin")), fixture.m_firstBytes);
	writeBytes(
		QDir(cachedModelPath).filePath(QStringLiteral("config.json")), fixture.m_secondBytes
	);
	deck::SpeechModelManager models(fixture.m_cacheRoot, fixture.m_manifestPath);
	deck::SpeechSetupController setup(&store, &models);
	setup.setApplicationDirectory(root.filePath(QStringLiteral("app/bin")));
	setup.setWorkingDirectory(root.filePath(QStringLiteral("work")));
	setup.setFixturePath(tinyFixturePath(fixture.m_temporary.path()));
	setup.setExpectedPhrase(QStringLiteral("fake spoken phrase"));
	setup.setProbeTimeoutMs(10000);
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::ModelPresent);

	writeBytes(
		QDir(cachedModelPath).filePath(QStringLiteral("model.bin")), QByteArrayLiteral("damaged")
	);
	setup.refresh();
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::Failed);
	QVERIFY(setup.summary().contains(QStringLiteral("damaged")));
	QVERIFY(!setup.verifyOffline());
	QVERIFY(setup.logs().join(QStringLiteral(" ")).contains(QStringLiteral("size mismatch")));

	QSignalSpy probeSpy(&setup, &deck::SpeechSetupController::probeFinished);
	QVERIFY(setup.restoreModelInstallation());
	QTRY_COMPARE_WITH_TIMEOUT(probeSpy.count(), 1, 10000);
	QVERIFY2(probeSpy.at(0).at(0).toBool(), qPrintable(probeSpy.at(0).at(1).toString()));
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::Ready);
	QCOMPARE(
		models.status(QStringLiteral("small")).m_state, deck::SpeechModelStatus::State::Present
	);
	const QString logs = setup.logs().join(QStringLiteral(" "));
	QVERIFY(logs.contains(QStringLiteral("Restoring")));
	QVERIFY(logs.contains(QStringLiteral("Verifying restored model installation")));
}

void AudioTest::speechSetupControllerStatesAndProbe()
{
	ScopedEnvironment workerOverride("PLAYTEST_WORKER");
	ScopedEnvironment pythonOverride("PLAYTEST_WORKER_PYTHON");
	ScopedEnvironment developerMode("PLAYTEST_DEVELOPER_MODE");
	ScopedEnvironment probeFailure("FAKE_WORKER_PROBE_FAIL");
	ScopedEnvironment workerSleep("FAKE_WORKER_SLEEP_MS");
	qunsetenv("PLAYTEST_DEVELOPER_MODE");
	qunsetenv("FAKE_WORKER_PROBE_FAIL");
	qunsetenv("FAKE_WORKER_SLEEP_MS");
	const QString python = pythonExecutable();
	if (python.isEmpty())
	{
		QSKIP("Python is not installed");
	}
	qputenv("PLAYTEST_WORKER_PYTHON", python.toUtf8());
	qputenv("PLAYTEST_WORKER", fakeWorkerPath().toUtf8());

	TinyModelFixture fixture;
	QVERIFY(fixture.prepare());
	const QDir root(fixture.m_temporary.path());
	const QString decoyWorking = root.filePath(QStringLiteral("decoy work"));
	writeBytes(
		QDir(decoyWorking).filePath(QStringLiteral("worker/worker.py")), QByteArrayLiteral("decoy")
	);
	const QString configPath = root.filePath(QStringLiteral("config.json"));
	QJsonObject project;
	project.insert(QStringLiteral("label"), QStringLiteral("Demo"));
	QJsonObject projects;
	projects.insert(QStringLiteral("demo"), project);
	QJsonObject whisper;
	whisper.insert(QStringLiteral("model"), QStringLiteral("small"));
	whisper.insert(QStringLiteral("device"), QStringLiteral("cpu"));
	whisper.insert(QStringLiteral("computeType"), QStringLiteral("int8"));
	whisper.insert(QStringLiteral("language"), QStringLiteral("en"));
	whisper.insert(QStringLiteral("cpuThreads"), 2);
	QJsonObject config;
	config.insert(QStringLiteral("outputDir"), QStringLiteral("sessions"));
	config.insert(QStringLiteral("projects"), projects);
	config.insert(QStringLiteral("whisper"), whisper);
	writeBytes(configPath, QJsonDocument(config).toJson());
	deck::ProjectStore store;
	QString loadError;
	QVERIFY2(store.load(configPath, &loadError), qPrintable(loadError));
	deck::SpeechModelManager models(fixture.m_cacheRoot, fixture.m_manifestPath);
	deck::SpeechSetupController setup(&store, &models);
	setup.setApplicationDirectory(root.filePath(QStringLiteral("app/bin")));
	setup.setWorkingDirectory(decoyWorking);
	setup.setFixturePath(tinyFixturePath(fixture.m_temporary.path()));
	setup.setExpectedPhrase(QStringLiteral("fake spoken phrase"));
	setup.setProbeTimeoutMs(10000);
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::RuntimeReadyModelAbsent);
	QVERIFY(!setup.canTranscribe());
	QSignalSpy changedSpy(&setup, &deck::SpeechSetupController::stateChanged);
	QSignalSpy probeSpy(&setup, &deck::SpeechSetupController::probeFinished);
	QSignalSpy configSpy(&setup, &deck::SpeechSetupController::workerConfigurationChanged);
	QVERIFY(setup.startInstall());
	QTRY_COMPARE_WITH_TIMEOUT(
		setup.state(), deck::SpeechSetupController::State::ModelPresent, 5000
	);
	QVERIFY(setup.canTranscribe());
	QVERIFY(!setup.resolvedModelPath().isEmpty());
	QVERIFY(changedSpy.count() >= 2);
	QVERIFY(configSpy.count() >= 1);
	QVERIFY(setup.startInstall());
	QVERIFY(setup.verifyOffline());
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::Verifying);
	QTRY_COMPARE_WITH_TIMEOUT(probeSpy.count(), 1, 10000);
	QVERIFY2(probeSpy.at(0).at(0).toBool(), qPrintable(probeSpy.at(0).at(1).toString()));
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::Ready);
	QVERIFY(setup.summary().contains(QStringLiteral("cpu")));
	QVERIFY(setup.details().contains(QStringLiteral("Language: en")));

	deck::WhisperConfig badCompute = store.whisper();
	badCompute.m_computeType = QStringLiteral("bad");
	QString updateError;
	QVERIFY2(store.updateWhisper(badCompute, &updateError), qPrintable(updateError));
	setup.refresh();
	probeSpy.clear();
	QVERIFY(setup.verifyOffline());
	QTRY_COMPARE_WITH_TIMEOUT(probeSpy.count(), 1, 10000);
	QVERIFY(!probeSpy.at(0).at(0).toBool());
	QVERIFY(probeSpy.at(0).at(1).toString().contains(QStringLiteral("Unsupported compute type")));
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::Failed);
	QVERIFY(setup.details().contains(QStringLiteral("Stage: model")));
	QVERIFY(setup.details().contains(QStringLiteral("exit reason: model")));

	badCompute.m_computeType = QStringLiteral("int8");
	QVERIFY2(store.updateWhisper(badCompute, &updateError), qPrintable(updateError));
	setup.refresh();
	qputenv("FAKE_WORKER_PROBE_FAIL", "match");
	probeSpy.clear();
	QVERIFY(setup.verifyOffline());
	QTRY_COMPARE_WITH_TIMEOUT(probeSpy.count(), 1, 10000);
	QVERIFY(!probeSpy.at(0).at(0).toBool());
	qunsetenv("FAKE_WORKER_PROBE_FAIL");
	setup.setProbeTimeoutMs(10000);
	probeSpy.clear();
	QVERIFY(setup.verifyOffline());
	QTRY_COMPARE_WITH_TIMEOUT(probeSpy.count(), 1, 10000);
	QVERIFY(probeSpy.at(0).at(0).toBool());
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::Ready);

	qputenv("FAKE_WORKER_SLEEP_MS", "800");
	setup.setProbeTimeoutMs(100);
	probeSpy.clear();
	QVERIFY(setup.verifyOffline());
	QTRY_COMPARE_WITH_TIMEOUT(probeSpy.count(), 1, 10000);
	QVERIFY(!probeSpy.at(0).at(0).toBool());
	QVERIFY(probeSpy.at(0).at(1).toString().contains(QStringLiteral("timed out")));
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::Failed);
	qunsetenv("FAKE_WORKER_SLEEP_MS");
	setup.setProbeTimeoutMs(10000);

	const QString damagedPath =
		QDir(setup.resolvedModelPath()).filePath(QStringLiteral("model.bin"));
	writeBytes(damagedPath, QByteArrayLiteral("damaged"));
	setup.refresh();
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::Failed);
	QVERIFY(setup.summary().contains(QStringLiteral("damaged")));
	QVERIFY(!setup.verifyOffline());
	QVERIFY(setup.importLocalModel(fixture.m_sourceDirectory));
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::ModelPresent);
	probeSpy.clear();
	QVERIFY(setup.verifyOffline());
	QTRY_COMPARE_WITH_TIMEOUT(probeSpy.count(), 1, 10000);
	QVERIFY(probeSpy.at(0).at(0).toBool());
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::Ready);

	ScopedEnvironment noWorkerOverride("PLAYTEST_WORKER");
	ScopedEnvironment noPythonOverride("PLAYTEST_WORKER_PYTHON");
	qunsetenv("PLAYTEST_WORKER");
	qunsetenv("PLAYTEST_WORKER_PYTHON");
	deck::WhisperConfig emptyPython = store.whisper();
	emptyPython.m_python.clear();
	QVERIFY2(store.updateWhisper(emptyPython, &updateError), qPrintable(updateError));
	deck::SpeechSetupController missingSetup(&store, &models);
	missingSetup.setApplicationDirectory(root.filePath(QStringLiteral("empty app/bin")));
	missingSetup.setWorkingDirectory(decoyWorking);
	QCOMPARE(missingSetup.state(), deck::SpeechSetupController::State::WorkerMissing);
	QVERIFY(missingSetup.summary().contains(QStringLiteral("Worker missing")));
	QVERIFY(!missingSetup.startInstall());
	QVERIFY(
		missingSetup.logs()
			.join(QStringLiteral(" "))
			.contains(QStringLiteral("runtime is missing")) ||
		missingSetup.details().contains(QStringLiteral("not installed"))
	);

	const QString legacyPython =
#ifdef Q_OS_WIN
		QDir(deck::ProjectStore::defaultWorkerVenvDirectory())
			.filePath(QStringLiteral("Scripts/python.exe"));
#else
		QDir(deck::ProjectStore::defaultWorkerVenvDirectory())
			.filePath(QStringLiteral("bin/python"));
#endif
	if (!QFileInfo::exists(legacyPython))
	{
		deck::WhisperConfig legacy = store.whisper();
		legacy.m_python = legacyPython;
		QVERIFY2(store.updateWhisper(legacy, &updateError), qPrintable(updateError));
		missingSetup.refresh();
		QCOMPARE(missingSetup.state(), deck::SpeechSetupController::State::WorkerMissing);
		QVERIFY(missingSetup.runtime().m_legacyAutoPath);
		QVERIFY(missingSetup.details().contains(QStringLiteral("worker-venv")));
	}

	qputenv("PLAYTEST_WORKER_PYTHON", python.toUtf8());
	qputenv("PLAYTEST_WORKER", fakeWorkerPath().toUtf8());
	deck::WhisperConfig restored = store.whisper();
	restored.m_python = python;
	QVERIFY2(store.updateWhisper(restored, &updateError), qPrintable(updateError));
	const QString cancelCache = root.filePath(QStringLiteral("setup cancel cache"));
	QVERIFY(fixture.writeManifest());
	deck::SpeechModelManager cancelModels(cancelCache, fixture.m_manifestPath);
	deck::SpeechSetupController cancelSetup(&store, &cancelModels);
	cancelSetup.setApplicationDirectory(root.filePath(QStringLiteral("app/bin")));
	cancelSetup.setWorkingDirectory(decoyWorking);
	QCOMPARE(cancelSetup.state(), deck::SpeechSetupController::State::RuntimeReadyModelAbsent);
	QVERIFY(cancelSetup.startInstall());
	cancelSetup.cancelInstall();
	QTRY_VERIFY_WITH_TIMEOUT(
		cancelSetup.state() != deck::SpeechSetupController::State::Installing &&
			cancelSetup.state() != deck::SpeechSetupController::State::ModelPresent &&
			cancelSetup.state() != deck::SpeechSetupController::State::Ready,
		5000
	);
	QVERIFY(cancelSetup.logs().join(QStringLiteral(" ")).contains(QStringLiteral("cancelled")));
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
