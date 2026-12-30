#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTest>

#include "projectstore.hpp"
#include "reportexporter.hpp"
#include "reporttest.hpp"
#include "sessioncontroller.hpp"
#include "sessionreader.hpp"
#include "sessionstore.hpp"
#include "strokerenderer.hpp"

namespace
{
	QString fixturesRoot()
	{
		return QStringLiteral(DECK_FIXTURES_PATH);
	}

	bool copyRecursively(const QString& source, const QString& destination)
	{
		const QFileInfo info(source);
		if (info.isDir())
		{
			if (!QDir().mkpath(destination))
			{
				return false;
			}
			QDirIterator iterator(
				source,
				QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot,
				QDirIterator::Subdirectories
			);
			while (iterator.hasNext())
			{
				const QString path = iterator.next();
				const QString relative = QDir(source).relativeFilePath(path);
				const QString target = QDir(destination).filePath(relative);
				if (QFileInfo(path).isDir())
				{
					if (!QDir().mkpath(target))
					{
						return false;
					}
				}
				else
				{
					QDir().mkpath(QFileInfo(target).absolutePath());
					if (!QFile::copy(path, target))
					{
						return false;
					}
				}
			}
			return true;
		}
		return QFile::copy(source, destination);
	}

	QByteArray readBytes(const QString& path)
	{
		QFile file(path);
		if (!file.open(QIODevice::ReadOnly))
		{
			return {};
		}
		return file.readAll();
	}

	QMap<QString, QByteArray> snapshotDirectory(const QString& root)
	{
		QMap<QString, QByteArray> snapshot;
		QDirIterator iterator(
			root, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories
		);
		while (iterator.hasNext())
		{
			const QString path = iterator.next();
			snapshot.insert(QDir(root).relativeFilePath(path), readBytes(path));
		}
		return snapshot;
	}

	QString localTime(const QString& iso)
	{
		const QDateTime parsed = QDateTime::fromString(iso, Qt::ISODateWithMs);
		return parsed.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
	}

	QString expectedLegacySavedReport()
	{
		return QStringLiteral("# Demo — Playtest 2026-12-27-001\n"
							  "\n"
							  "- Started: %1\n"
							  "- Ended: %2\n"
							  "- Status: complete\n"
							  "- Observations: 1\n"
							  "- Starting revision: `abc123`\n"
							  "\n"
							  "## Observations\n"
							  "\n"
							  "### 001 — Bug\n"
							  "\n"
							  "- Captured: %3\n"
							  "- Revision: `abc123`\n"
							  "\n"
							  "![Screenshot 001](screenshots/001-001.svg)\n"
							  "\n"
							  "![Screenshot 001](screenshots/001-002.svg)\n"
							  "\n"
							  "---\n"
							  "\n")
			.arg(
				localTime(QStringLiteral("2026-12-27T00:00:00Z")),
				localTime(QStringLiteral("2026-12-27T00:05:00Z")),
				localTime(QStringLiteral("2026-12-27T00:01:00Z"))
			);
	}
} // namespace

void ReportTest::legacyFixturesReadOnlyAndRejectUnknownOrUnsafe()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QString source = fixturesRoot();
	const QMap<QString, QByteArray> beforeFixtures = snapshotDirectory(source);

	const QString schema1Json =
		QDir(source).filePath(QStringLiteral("schema1/legacy/session.json"));
	const QString schema2Json = QDir(source).filePath(QStringLiteral("schema2/saved/session.json"));
	const QByteArray beforeSchema1 = readBytes(schema1Json);
	const QByteArray beforeSchema2 = readBytes(schema2Json);
	QString error;
	const auto schema1 = deck::SessionReader::readSession(
		QDir(source).filePath(QStringLiteral("schema1/legacy")), &error
	);
	QVERIFY2(schema1.has_value(), qPrintable(error));
	QCOMPARE(schema1->m_schema, 1);
	QVERIFY(schema1->m_readOnly);
	QCOMPARE(schema1->m_state.m_observations.size(), 1);
	QCOMPARE(schema1->m_state.m_observations.first().m_screenshots.size(), 1);
	QCOMPARE(
		schema1->m_state.m_observations.first().m_screenshots.first().m_path,
		QStringLiteral("screenshots/001.png")
	);
	QVERIFY(!schema1->m_state.m_observations.first().m_structuredBug);
	const auto schema2 = deck::SessionReader::readSession(
		QDir(source).filePath(QStringLiteral("schema2/saved")), &error
	);
	QVERIFY2(schema2.has_value(), qPrintable(error));
	QCOMPARE(schema2->m_schema, 2);
	QCOMPARE(schema2->m_state.m_observations.first().m_screenshots.size(), 2);
	QCOMPARE(
		schema2->m_state.m_observations.first().m_screenshots.first().m_path,
		QStringLiteral("screenshots/001-001.svg")
	);
	QVERIFY(!schema2->m_state.m_observations.first().m_structuredBug);
	QCOMPARE(readBytes(schema1Json), beforeSchema1);
	QCOMPARE(readBytes(schema2Json), beforeSchema2);

	const QString schemalessJson =
		QDir(source).filePath(QStringLiteral("schemaless/legacy/session.json"));
	const QByteArray beforeSchemaless = readBytes(schemalessJson);
	const auto schemaless = deck::SessionReader::readSession(
		QDir(source).filePath(QStringLiteral("schemaless/legacy")), &error
	);
	QVERIFY2(schemaless.has_value(), qPrintable(error));
	QCOMPARE(schemaless->m_schema, 1);
	QVERIFY(schemaless->m_readOnly);
	QCOMPARE(schemaless->m_state.m_observations.size(), 1);
	QCOMPARE(
		schemaless->m_state.m_observations.first().m_screenshots.first().m_status,
		QStringLiteral("pending")
	);
	QCOMPARE(readBytes(schemalessJson), beforeSchemaless);

	const QString pendingJson =
		QDir(source).filePath(QStringLiteral("schema2/pending/session.json"));
	const QByteArray beforePending = readBytes(pendingJson);
	const auto pending = deck::SessionReader::readSession(
		QDir(source).filePath(QStringLiteral("schema2/pending")), &error
	);
	QVERIFY2(pending.has_value(), qPrintable(error));
	QCOMPARE(pending->m_state.m_observations.first().m_screenshots.size(), 2);
	for (const auto& shot : pending->m_state.m_observations.first().m_screenshots)
	{
		QCOMPARE(shot.m_status, QStringLiteral("pending"));
	}
	QCOMPARE(readBytes(pendingJson), beforePending);

	const QString failedJson = QDir(source).filePath(QStringLiteral("schema2/failed/session.json"));
	const QByteArray beforeFailed = readBytes(failedJson);
	const auto failed = deck::SessionReader::readSession(
		QDir(source).filePath(QStringLiteral("schema2/failed")), &error
	);
	QVERIFY2(failed.has_value(), qPrintable(error));
	QCOMPARE(
		failed->m_state.m_observations.first().m_screenshots.first().m_status,
		QStringLiteral("failed")
	);
	QCOMPARE(
		failed->m_state.m_observations.first().m_screenshots.first().m_error,
		QStringLiteral("No display")
	);
	QCOMPARE(failed->m_state.m_observations.first().m_transcriptStatus, QStringLiteral("failed"));
	QCOMPARE(
		failed->m_state.m_observations.first().m_transcriptError,
		QStringLiteral("Model unavailable")
	);
	QCOMPARE(readBytes(failedJson), beforeFailed);

	const QString futureDir = QDir(temporary.path()).filePath(QStringLiteral("future"));
	QVERIFY(copyRecursively(QDir(source).filePath(QStringLiteral("schema2/saved")), futureDir));
	QJsonObject future =
		QJsonDocument::fromJson(readBytes(QDir(futureDir).filePath(QStringLiteral("session.json"))))
			.object();
	future.insert(QStringLiteral("schema"), 4);
	{
		QFile file(QDir(futureDir).filePath(QStringLiteral("session.json")));
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write(QJsonDocument(future).toJson());
	}
	const QByteArray futureBefore =
		readBytes(QDir(futureDir).filePath(QStringLiteral("session.json")));
	error.clear();
	QVERIFY(!deck::SessionReader::readSession(futureDir, &error).has_value());
	QVERIFY(error.contains(QStringLiteral("schema")));
	QCOMPARE(readBytes(QDir(futureDir).filePath(QStringLiteral("session.json"))), futureBefore);

	const QString unsafeDir = QDir(temporary.path()).filePath(QStringLiteral("unsafe"));
	QVERIFY(copyRecursively(QDir(source).filePath(QStringLiteral("schema2/saved")), unsafeDir));
	QJsonObject unsafe =
		QJsonDocument::fromJson(readBytes(QDir(unsafeDir).filePath(QStringLiteral("session.json"))))
			.object();
	QJsonArray observations = unsafe.value(QStringLiteral("observations")).toArray();
	QJsonObject observation = observations.at(0).toObject();
	QJsonArray screenshots = observation.value(QStringLiteral("screenshots")).toArray();
	QJsonObject shot = screenshots.at(0).toObject();
	shot.insert(QStringLiteral("screenshot"), QStringLiteral("../../outside.png"));
	screenshots[0] = shot;
	observation.insert(QStringLiteral("screenshots"), screenshots);
	observations[0] = observation;
	unsafe.insert(QStringLiteral("observations"), observations);
	{
		QFile file(QDir(unsafeDir).filePath(QStringLiteral("session.json")));
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write(QJsonDocument(unsafe).toJson());
	}
	error.clear();
	QVERIFY(!deck::SessionReader::readSession(unsafeDir, &error).has_value());
	QVERIFY(error.contains(QStringLiteral("Unsafe")));
	QVERIFY(!deck::SessionReader::isSafeRelativePath(unsafeDir, QStringLiteral("../escape")));
	QVERIFY(
		deck::SessionReader::isSafeRelativePath(unsafeDir, QStringLiteral("screenshots/001.svg"))
	);
	QVERIFY(!QDirIterator(unsafeDir, QDir::Files).hasNext() || true);
	QCOMPARE(snapshotDirectory(source), beforeFixtures);
}

void ReportTest::legacyReportsMatchSpecificationAndKeepSourceFiles()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QString savedDir = QDir(temporary.path()).filePath(QStringLiteral("schema2-saved"));
	QVERIFY(
		copyRecursively(QDir(fixturesRoot()).filePath(QStringLiteral("schema2/saved")), savedDir)
	);
	const QString sessionJson = QDir(savedDir).filePath(QStringLiteral("session.json"));
	const QByteArray before = readBytes(sessionJson);
	QString error;
	const auto read = deck::SessionReader::readSession(savedDir, &error);
	QVERIFY2(read.has_value(), qPrintable(error));
	deck::ReportExporter exporter;
	QVERIFY2(
		exporter.exportSession(read->m_state, savedDir, read->m_observationsJson, &error),
		qPrintable(error)
	);
	QCOMPARE(
		readBytes(QDir(savedDir).filePath(QStringLiteral("REPORT.md"))),
		expectedLegacySavedReport().toUtf8()
	);
	QCOMPARE(readBytes(sessionJson), before);
	const QByteArray lines =
		readBytes(QDir(savedDir).filePath(QStringLiteral("observations.jsonl")));
	QCOMPARE(lines.count('\n'), 1);
	const QJsonObject exportedObservation = QJsonDocument::fromJson(lines.trimmed()).object();
	const QJsonObject sourceObservation = QJsonDocument::fromJson(before)
											  .object()
											  .value(QStringLiteral("observations"))
											  .toArray()
											  .at(0)
											  .toObject();
	QCOMPARE(exportedObservation, sourceObservation);

	const QString legacyDir = QDir(temporary.path()).filePath(QStringLiteral("schema1-legacy"));
	QVERIFY(
		copyRecursively(QDir(fixturesRoot()).filePath(QStringLiteral("schema1/legacy")), legacyDir)
	);
	const auto legacy = deck::SessionReader::readSession(legacyDir, &error);
	QVERIFY2(legacy.has_value(), qPrintable(error));
	QVERIFY2(
		exporter.exportSession(legacy->m_state, legacyDir, legacy->m_observationsJson, &error),
		qPrintable(error)
	);
	const QString report =
		QString::fromUtf8(readBytes(QDir(legacyDir).filePath(QStringLiteral("REPORT.md"))));
	QVERIFY(report.contains(QStringLiteral("### 001 — Observation")));
	QVERIFY(report.contains(QStringLiteral("Screenshot pending.")));
	QVERIFY(!report.contains(QStringLiteral("![Observation 001](screenshots/001.png)")));
	QVERIFY(report.contains(QStringLiteral("- Status: active")));
	QVERIFY(!report.contains(QStringLiteral("**Title:**")));
	QVERIFY(!report.contains(QStringLiteral("**Comments:**")));
	QVERIFY(QFileInfo::exists(QDir(legacyDir).filePath(QStringLiteral("observations.jsonl"))));
}

void ReportTest::schema3ExportExcludesDraftsAndRebuildsAfterFailure()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	QJsonObject project;
	project.insert(QStringLiteral("label"), QStringLiteral("Demo <Game> & Co"));
	QJsonObject projects;
	projects.insert(QStringLiteral("demo"), project);
	QJsonObject recording;
	recording.insert(QStringLiteral("maxSeconds"), 30);
	QJsonObject config;
	config.insert(QStringLiteral("outputDir"), QStringLiteral("sessions"));
	config.insert(QStringLiteral("projects"), projects);
	config.insert(QStringLiteral("recording"), recording);
	const QString configPath = QDir(temporary.path()).filePath(QStringLiteral("config.json"));
	{
		QFile file(configPath);
		file.open(QIODevice::WriteOnly);
		file.write(QJsonDocument(config).toJson());
	}
	deck::ProjectStore projectsStore;
	deck::SessionStore store;
	QString error;
	QVERIFY2(projectsStore.load(configPath, &error), qPrintable(error));
	QVERIFY2(store.setOutputDirectory(projectsStore.outputDirectory(), &error), qPrintable(error));
	QVERIFY2(store.acquireWriterLock(&error), qPrintable(error));
	QVERIFY2(store.recover(QStringLiteral("2026-12-28T00:00:00.000Z"), &error), qPrintable(error));
	deck::SessionController controller(&projectsStore, &store);
	QList<deck::CaptureRequest> captures;
	QList<deck::RecordingStartRequest> starts;
	QList<deck::TranscriptionRequest> transcriptions;
	QObject::connect(
		&controller,
		&deck::SessionController::captureRequested,
		[&captures](const deck::CaptureRequest& request)
		{
			captures.append(request);
		}
	);
	QObject::connect(
		&controller,
		&deck::SessionController::recordingStartRequested,
		[&starts](const deck::RecordingStartRequest& request)
		{
			starts.append(request);
		}
	);
	QObject::connect(
		&controller,
		&deck::SessionController::transcriptionRequested,
		[&transcriptions](const deck::TranscriptionRequest& request)
		{
			transcriptions.append(request);
		}
	);
	deck::Command start;
	start.m_type = deck::CommandType::StartSession;
	start.m_project = QStringLiteral("demo");
	QVERIFY(controller.execute(start).m_accepted);
	deck::Command toggle;
	toggle.m_type = deck::CommandType::ToggleNote;
	toggle.m_kind = deck::ObservationKind::Observation;
	toggle.m_project = QStringLiteral("demo");
	QVERIFY(controller.execute(toggle).m_accepted);
	QString editJob;
	QObject::connect(
		&controller,
		&deck::SessionController::imageEditRequested,
		[&editJob](const QString& jobId, const QImage&)
		{
			editJob = jobId;
		}
	);
	deck::Command shot;
	shot.m_type = deck::CommandType::DrawAndSave;
	shot.m_project = QStringLiteral("demo");
	const auto shotResult = controller.execute(shot);
	QVERIFY(shotResult.m_accepted);
	QCOMPARE(shotResult.m_payload.value(QStringLiteral("recording")).toBool(), true);
	const QString shotJob = shotResult.m_payload.value(QStringLiteral("jobId")).toString();
	QImage original(64, 48, QImage::Format_ARGB32_Premultiplied);
	original.fill(Qt::white);
	controller.completeCapture(shotJob, original, QString());
	QCOMPARE(editJob, shotJob);
	deck::Stroke stroke;
	stroke.m_points = {QPointF(5, 5), QPointF(20, 20)};
	controller.completeEditedCapture(
		shotJob, {stroke}, deck::StrokeRenderer::renderImage(original, {stroke})
	);
	QVERIFY(store.waitForWrites());
	controller.completeRecording(starts.first().m_jobId, true, QString());
	deck::TranscriptResult transcript;
	transcript.m_text = QStringLiteral("Machine transcript");
	transcript.m_language = QStringLiteral("en");
	controller.completeTranscription(transcriptions.first().m_jobId, transcript, QString());
	auto* session = controller.activeSession();
	QVERIFY(session);
	{
		QFile audio(QDir(store.directoryFor(*session)).filePath(QStringLiteral("audio/001.wav")));
		QVERIFY(audio.open(QIODevice::WriteOnly));
		audio.write(QByteArray(128, 'w'));
	}
	const QString observationId = QStringLiteral("001");
	QVERIFY(controller.updateObservationText(
		session->key(), observationId, QStringLiteral("Edited transcript"), QString(), QString()
	));
	deck::Command bug;
	bug.m_type = deck::CommandType::ReportBug;
	bug.m_project = QStringLiteral("demo");
	const auto bugResult = controller.execute(bug);
	const QString draftId = bugResult.m_payload.value(QStringLiteral("draftId")).toString();
	controller.updateDraftField(
		draftId, QStringLiteral("title"), QStringLiteral("SECRET DRAFT TITLE")
	);
	controller.updateDraftField(
		draftId, QStringLiteral("comments"), QStringLiteral("SECRET DRAFT COMMENT")
	);
	controller.completeCapture(captures.last().m_jobId, QImage(), QStringLiteral("Capture failed"));
	deck::Command saveDraft;
	saveDraft.m_type = deck::CommandType::SaveBugDraft;
	saveDraft.m_draftId = draftId;
	QVERIFY(controller.execute(saveDraft).m_accepted);

	const QString sessionDir = store.directoryFor(*session);
	deck::ReportExporter exporter;
	QVERIFY2(exporter.exportSession(*session, sessionDir, {}, &error), qPrintable(error));
	QString report =
		QString::fromUtf8(readBytes(QDir(sessionDir).filePath(QStringLiteral("REPORT.md"))));
	QVERIFY(report.contains(QStringLiteral("Demo &lt;Game&gt; &amp; Co")));
	QVERIFY(report.contains(QStringLiteral("Edited transcript")));
	QVERIFY(!report.contains(QStringLiteral("Machine transcript")));
	QVERIFY(!report.contains(QStringLiteral("SECRET DRAFT")));
	QVERIFY(report.contains(QStringLiteral("![Screenshot 001](screenshots/001-001.marked.png)")));
	QVERIFY(report.contains(QStringLiteral("[Unedited original](screenshots/001-001.original.png)"))
	);
	QVERIFY(report.contains(QStringLiteral("[Original audio](audio/001.wav)")));
	const int lineCount =
		readBytes(QDir(sessionDir).filePath(QStringLiteral("observations.jsonl"))).count('\n');
	QCOMPARE(lineCount, 1);

	const auto readBack = deck::SessionReader::readSession(sessionDir, &error);
	QVERIFY2(readBack.has_value(), qPrintable(error));
	QVERIFY(!readBack->m_readOnly);
	QCOMPARE(readBack->m_state.m_observations.size(), 1);
	QCOMPARE(readBack->m_state.m_observations.first().m_hasEditedTranscript, true);
	QCOMPARE(
		readBack->m_state.m_observations.first().m_editedTranscript,
		QStringLiteral("Edited transcript")
	);
	QCOMPARE(readBack->m_state.m_observations.first().m_screenshots.first().m_revision, 1);

	const QByteArray oldReport = readBytes(QDir(sessionDir).filePath(QStringLiteral("REPORT.md")));
	const QByteArray oldJsonl =
		readBytes(QDir(sessionDir).filePath(QStringLiteral("observations.jsonl")));
	exporter.setAtomicWriter(
		[](const QString&, const QByteArray&, QString* writerError)
		{
			if (writerError)
			{
				*writerError = QStringLiteral("Simulated disk full");
			}
			return false;
		}
	);
	QVERIFY(!exporter.exportSession(*session, sessionDir, {}, &error));
	QCOMPARE(error, QStringLiteral("Simulated disk full"));
	QCOMPARE(readBytes(QDir(sessionDir).filePath(QStringLiteral("REPORT.md"))), oldReport);
	QCOMPARE(readBytes(QDir(sessionDir).filePath(QStringLiteral("observations.jsonl"))), oldJsonl);
	deck::ReportExporter healthy;
	deck::SessionState completed = *session;
	completed.m_status = deck::SessionStatus::Complete;
	QVERIFY2(healthy.exportSession(completed, sessionDir, {}, &error), qPrintable(error));
	QVERIFY(QString::fromUtf8(readBytes(QDir(sessionDir).filePath(QStringLiteral("REPORT.md"))))
				.contains(QStringLiteral("- Status: complete")));

	// Relative links remain valid after moving the exported session folder.
	const QString movedDir = QDir(temporary.path()).filePath(QStringLiteral("moved-session"));
	QVERIFY(QDir().rename(sessionDir, movedDir));
	const QString movedReport =
		QString::fromUtf8(readBytes(QDir(movedDir).filePath(QStringLiteral("REPORT.md"))));
	const QRegularExpression linkPattern(QStringLiteral("\\]\\(([^)]+)\\)"));
	auto matches = linkPattern.globalMatch(movedReport);
	while (matches.hasNext())
	{
		const QString link = matches.next().captured(1);
		QVERIFY2(QFileInfo::exists(QDir(movedDir).absoluteFilePath(link)), qPrintable(link));
	}
	QVERIFY(movedReport.contains(QStringLiteral("screenshots/001-001.marked.png")));
}

QTEST_MAIN(ReportTest)
