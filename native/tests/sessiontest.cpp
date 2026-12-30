#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTextStream>

#include "gitmetadataprovider.hpp"
#include "projectstore.hpp"
#include "sessioncontroller.hpp"
#include "sessionstore.hpp"
#include "sessiontest.hpp"
#include "stroke.hpp"
#include "strokerenderer.hpp"

namespace
{
	QString writeConfig(const QDir& directory, const QJsonObject& projects)
	{
		QJsonObject recording;
		recording.insert(QStringLiteral("maxSeconds"), 30);
		QJsonObject whisper;
		whisper.insert(QStringLiteral("device"), QStringLiteral("cpu"));
		QJsonObject config;
		config.insert(QStringLiteral("outputDir"), QStringLiteral("sessions"));
		config.insert(QStringLiteral("projects"), projects);
		config.insert(QStringLiteral("recording"), recording);
		config.insert(QStringLiteral("whisper"), whisper);
		const QString path = directory.filePath(QStringLiteral("config.json"));
		QFile file(path);
		file.open(QIODevice::WriteOnly);
		file.write(QJsonDocument(config).toJson());
		file.close();
		return path;
	}

	QJsonObject projectObject(const QString& label, const QString& repo = {})
	{
		QJsonObject project;
		project.insert(QStringLiteral("label"), label);
		if (!repo.isEmpty())
		{
			project.insert(QStringLiteral("repo"), repo);
		}
		return project;
	}

	struct Fixture
	{
		explicit Fixture(bool autoGit = false)
		{
			const bool ok = m_temporary.isValid();
			Q_UNUSED(ok);
			QJsonObject projects;
			projects.insert(QStringLiteral("demo"), projectObject(QStringLiteral("Demo")));
			projects.insert(QStringLiteral("other"), projectObject(QStringLiteral("Other")));
			if (autoGit)
			{
				projects.insert(
					QStringLiteral("repo"),
					projectObject(
						QStringLiteral("Repo"), m_temporary.filePath(QStringLiteral("repo"))
					)
				);
			}
			const QString configPath = writeConfig(QDir(m_temporary.path()), projects);
			QString error;
			m_valid = m_projectsStore.load(configPath, &error);
			QVERIFY2(m_valid, qPrintable(error));
			QVERIFY(m_store.setOutputDirectory(m_projectsStore.outputDirectory(), &error));
			QVERIFY2(m_store.acquireWriterLock(&error), qPrintable(error));
			QVERIFY2(
				m_store.recover(QStringLiteral("2026-12-28T00:00:00.000Z"), &error),
				qPrintable(error)
			);
			m_controller = std::make_unique<deck::SessionController>(&m_projectsStore, &m_store);
			m_controller->setClock(
				[this]()
				{
					return QDateTime::fromString(
							   QStringLiteral("2026-12-28T01:00:00.000Z"), Qt::ISODateWithMs
					)
						.addSecs(static_cast<qint64>(m_tick++));
				},
				[]()
				{
					return QStringLiteral("2026-12-28");
				}
			);
			QObject::connect(
				m_controller.get(),
				&deck::SessionController::captureRequested,
				[this](const deck::CaptureRequest& request)
				{
					m_captures.insert(request.m_jobId, request);
				}
			);
			QObject::connect(
				m_controller.get(),
				&deck::SessionController::recordingStartRequested,
				[this](const deck::RecordingStartRequest& request)
				{
					m_starts.insert(request.m_jobId, request);
					m_activeRecordingJob = request.m_jobId;
				}
			);
			QObject::connect(
				m_controller.get(),
				&deck::SessionController::recordingStopRequested,
				[this](const deck::RecordingStopRequest& request)
				{
					m_stops.append(request.m_jobId);
				}
			);
			QObject::connect(
				m_controller.get(),
				&deck::SessionController::transcriptionRequested,
				[this](const deck::TranscriptionRequest& request)
				{
					m_transcriptions.insert(request.m_jobId, request);
				}
			);
			QObject::connect(
				m_controller.get(),
				&deck::SessionController::gitSnapshotRequested,
				[this](const QString& jobId, const QString& repo)
				{
					Q_UNUSED(repo);
					m_gitRequests.append(jobId);
				}
			);
		}

		deck::Command command(deck::CommandType type, const QString& project = QString())
		{
			deck::Command value;
			value.m_requestId = QStringLiteral("request-%1").arg(++m_requestCounter);
			value.m_type = type;
			value.m_project = project;
			return value;
		}

		deck::Command start(const QString& project = QStringLiteral("demo"))
		{
			return command(deck::CommandType::StartSession, project);
		}
		deck::Command end(const QString& project = QStringLiteral("demo"))
		{
			return command(deck::CommandType::EndSession, project);
		}
		deck::Command toggle(
			deck::ObservationKind kind = deck::ObservationKind::Observation,
			const QString& project = QStringLiteral("demo")
		)
		{
			auto value = command(deck::CommandType::ToggleNote, project);
			value.m_kind = kind;
			return value;
		}
		deck::Command capture(
			deck::ObservationKind kind = deck::ObservationKind::Screenshot,
			const QString& project = QStringLiteral("demo")
		)
		{
			auto value = command(deck::CommandType::CaptureScreenshot, project);
			value.m_kind = kind;
			return value;
		}

		QString activeKey() const
		{
			const auto* active = m_controller->activeSession();
			return active ? active->key() : QString();
		}

		QTemporaryDir m_temporary;
		deck::ProjectStore m_projectsStore;
		deck::SessionStore m_store;
		std::unique_ptr<deck::SessionController> m_controller;
		bool m_valid = false;
		QMap<QString, deck::CaptureRequest> m_captures;
		QMap<QString, deck::RecordingStartRequest> m_starts;
		QMap<QString, deck::TranscriptionRequest> m_transcriptions;
		QStringList m_stops;
		QStringList m_gitRequests;
		QString m_activeRecordingJob;
		int m_requestCounter = 0;
		quint64 m_tick = 0;
	};
} // namespace

void SessionTest::startEndRejectionsAndSessionNumbering()
{
	Fixture fixture;
	auto beforeStart = fixture.m_controller->execute(
		fixture.command(deck::CommandType::CaptureScreenshot, QStringLiteral("demo"))
	);
	QCOMPARE(beforeStart.m_statusCode, 409);
	QCOMPARE(beforeStart.m_error, QStringLiteral("Start a playtest first"));

	auto badProject = fixture.m_controller->execute(fixture.start(QStringLiteral("../bad")));
	QCOMPARE(badProject.m_statusCode, 400);
	auto unknownProject = fixture.m_controller->execute(fixture.start(QStringLiteral("unknown")));
	QCOMPARE(unknownProject.m_statusCode, 400);

	const auto started = fixture.m_controller->execute(fixture.start());
	QVERIFY(started.m_accepted);
	QCOMPARE(
		started.m_payload.value(QStringLiteral("id")).toString(), QStringLiteral("2026-12-28-001")
	);
	QCOMPARE(
		started.m_payload.value(QStringLiteral("status")).toString(), QStringLiteral("active")
	);
	QVERIFY(QFileInfo::exists(fixture.m_store.directoryFor(
		QStringLiteral("demo"), QStringLiteral("2026-12-28-001") + QStringLiteral("/session.json")
	)));
	const auto* session = fixture.m_controller->activeSession();
	QVERIFY(session);
	QCOMPARE(session->m_schema, 3);
	QCOMPARE(session->m_status, deck::SessionStatus::Active);
	QCOMPARE(session->m_gitStatus, QStringLiteral("unavailable"));
	QVERIFY(session->m_pendingJobs.size() >= 1);
	QCOMPARE(session->m_pendingJobs.first().m_kind, deck::JobKind::Git);
	QCOMPARE(session->m_pendingJobs.first().m_status, QStringLiteral("failed"));

	auto duplicate = fixture.m_controller->execute(fixture.start());
	QCOMPARE(duplicate.m_statusCode, 409);
	QCOMPARE(duplicate.m_error, QStringLiteral("A playtest is already active"));

	const auto ended = fixture.m_controller->execute(fixture.end());
	QVERIFY(ended.m_accepted);
	QCOMPARE(
		ended.m_payload.value(QStringLiteral("status")).toString(), QStringLiteral("complete")
	);
	QVERIFY(fixture.m_controller->activeSession() == nullptr);

	const auto nextStart = fixture.m_controller->execute(fixture.start());
	QVERIFY(nextStart.m_accepted);
	QCOMPARE(
		nextStart.m_payload.value(QStringLiteral("id")).toString(), QStringLiteral("2026-12-28-002")
	);

	auto wrongProject = fixture.m_controller->execute(fixture.end(QStringLiteral("other")));
	QCOMPARE(wrongProject.m_statusCode, 409);
	QCOMPARE(wrongProject.m_error, QStringLiteral("A different project is active"));
}

void SessionTest::reverseCaptureCompletionsPreserveOwnershipAndOrder()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	const auto first = fixture.m_controller->execute(fixture.capture());
	const auto second =
		fixture.m_controller->execute(fixture.capture(deck::ObservationKind::Bookmark));
	QVERIFY(first.m_accepted);
	QVERIFY(second.m_accepted);
	QCOMPARE(fixture.m_captures.size(), 2);
	const QString firstJob = first.m_payload.value(QStringLiteral("jobId")).toString();
	const QString secondJob = second.m_payload.value(QStringLiteral("jobId")).toString();
	QVERIFY(firstJob != secondJob);

	QImage red(8, 6, QImage::Format_RGB32);
	red.fill(Qt::red);
	QImage blue(5, 4, QImage::Format_RGB32);
	blue.fill(Qt::blue);
	fixture.m_controller->completeCapture(secondJob, red, QString());
	QVERIFY(fixture.m_store.waitForWrites());
	fixture.m_controller->completeCapture(firstJob, blue, QString());
	QVERIFY(fixture.m_store.waitForWrites());

	const auto* session = fixture.m_controller->activeSession();
	QVERIFY(session);
	QCOMPARE(session->m_observations.size(), 2);
	const auto& one = session->m_observations[0];
	const auto& two = session->m_observations[1];
	QCOMPARE(one.m_id, QStringLiteral("001"));
	QCOMPARE(two.m_id, QStringLiteral("002"));
	QCOMPARE(one.m_kind, deck::ObservationKind::Screenshot);
	QCOMPARE(two.m_kind, deck::ObservationKind::Bookmark);
	QCOMPARE(one.m_screenshots.size(), 1);
	QCOMPARE(two.m_screenshots.size(), 1);
	QCOMPARE(one.m_screenshots[0].m_status, QStringLiteral("saved"));
	QCOMPARE(two.m_screenshots[0].m_status, QStringLiteral("saved"));
	QVERIFY(one.m_screenshots[0].m_id != two.m_screenshots[0].m_id);
	QCOMPARE(one.m_screenshots[0].m_width, 5);
	QCOMPARE(two.m_screenshots[0].m_width, 8);
	const QImage firstSaved(fixture.m_store.absoluteMediaPath(*session, one.m_screenshots[0].m_path)
	);
	const QImage secondSaved(
		fixture.m_store.absoluteMediaPath(*session, two.m_screenshots[0].m_path)
	);
	QCOMPARE(firstSaved.pixelColor(0, 0), QColor(Qt::blue));
	QCOMPARE(secondSaved.pixelColor(0, 0), QColor(Qt::red));
	QVERIFY(one.m_screenshots[0].m_capturedAt < two.m_screenshots[0].m_capturedAt);
}

void SessionTest::lateCaptureAfterNewSessionStaysWithOriginalOwner()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	const auto firstCapture = fixture.m_controller->execute(fixture.capture());
	const QString firstKey = fixture.activeKey();
	const QString jobId = firstCapture.m_payload.value(QStringLiteral("jobId")).toString();
	QVERIFY(fixture.m_controller->execute(fixture.end()).m_accepted);
	const auto* oldSession = fixture.m_store.session(firstKey);
	QVERIFY(oldSession);
	QCOMPARE(oldSession->m_status, deck::SessionStatus::Finalizing);

	const auto secondStart = fixture.m_controller->execute(fixture.start());
	QVERIFY(secondStart.m_accepted);
	const QString secondKey = fixture.activeKey();
	QVERIFY(secondKey != firstKey);

	QImage image(6, 6, QImage::Format_RGB32);
	image.fill(Qt::green);
	fixture.m_controller->completeCapture(jobId, image, QString());
	QVERIFY(fixture.m_store.waitForWrites());

	oldSession = fixture.m_store.session(firstKey);
	QVERIFY(oldSession);
	QCOMPARE(oldSession->m_status, deck::SessionStatus::Complete);
	QCOMPARE(oldSession->m_observations[0].m_screenshots[0].m_status, QStringLiteral("saved"));
	const auto* newSession = fixture.m_store.session(secondKey);
	QVERIFY(newSession);
	QCOMPARE(newSession->m_status, deck::SessionStatus::Active);
	QCOMPARE(newSession->m_observations.size(), 0);
	QVERIFY(QFileInfo::exists(fixture.m_store.absoluteMediaPath(
		*oldSession, oldSession->m_observations[0].m_screenshots[0].m_path
	)));
}

void SessionTest::attachmentWindowExcludesStoppingQueuedAndTranscribing()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	const auto toggle = fixture.m_controller->execute(fixture.toggle());
	QVERIFY(toggle.m_accepted);
	QCOMPARE(fixture.m_starts.size(), 1);
	const QString recordingJob = fixture.m_activeRecordingJob;
	QVERIFY(!recordingJob.isEmpty());

	const auto attachedCapture = fixture.m_controller->execute(fixture.capture());
	QVERIFY(attachedCapture.m_accepted);
	QVERIFY(attachedCapture.m_payload.value(QStringLiteral("recording")).toBool());
	QCOMPARE(
		attachedCapture.m_payload.value(QStringLiteral("id")).toString(), QStringLiteral("001")
	);
	auto* session = fixture.m_controller->activeSession();
	QVERIFY(session);
	QCOMPARE(
		session->m_observations[0].m_screenshots[0].m_path,
		QStringLiteral("screenshots/001-001.png")
	);
	QImage image(4, 4, QImage::Format_RGB32);
	image.fill(Qt::white);
	fixture.m_controller->completeCapture(
		attachedCapture.m_payload.value(QStringLiteral("jobId")).toString(), image, QString()
	);
	QVERIFY(fixture.m_store.waitForWrites());

	const auto stop = fixture.m_controller->execute(fixture.toggle());
	QVERIFY(stop.m_accepted);
	QCOMPARE(stop.m_payload.value(QStringLiteral("status")).toString(), QStringLiteral("stopping"));
	QCOMPARE(fixture.m_stops.size(), 1);

	const auto whileStopping = fixture.m_controller->execute(fixture.capture());
	QVERIFY(whileStopping.m_accepted);
	QVERIFY(!whileStopping.m_payload.value(QStringLiteral("recording")).toBool());
	QCOMPARE(whileStopping.m_payload.value(QStringLiteral("id")).toString(), QStringLiteral("002"));
	QCOMPARE(
		session->m_observations[1].m_screenshots[0].m_path, QStringLiteral("screenshots/002.png")
	);

	fixture.m_controller->completeRecording(recordingJob, true, QString());
	QCOMPARE(fixture.m_transcriptions.size(), 1);
	const auto whileQueued = fixture.m_controller->execute(fixture.capture());
	QVERIFY(whileQueued.m_accepted);
	QVERIFY(!whileQueued.m_payload.value(QStringLiteral("recording")).toBool());
	QCOMPARE(whileQueued.m_payload.value(QStringLiteral("id")).toString(), QStringLiteral("003"));
	QCOMPARE(fixture.m_transcriptions.size(), 1);
	const QString transcriptionJob = fixture.m_transcriptions.firstKey();
	deck::TranscriptResult transcript;
	transcript.m_text = QStringLiteral("Attached note");
	transcript.m_language = QStringLiteral("en");
	fixture.m_controller->completeTranscription(transcriptionJob, transcript, QString());
	const auto afterTranscription = fixture.m_controller->execute(fixture.capture());
	QVERIFY(afterTranscription.m_accepted);
	QVERIFY(!afterTranscription.m_payload.value(QStringLiteral("recording")).toBool());
	QCOMPARE(
		afterTranscription.m_payload.value(QStringLiteral("id")).toString(), QStringLiteral("004")
	);
	QCOMPARE(session->m_observations[0].m_screenshots.size(), 1);
	QVERIFY(
		session->m_observations[1].m_screenshots[0].m_kind == deck::ObservationKind::Screenshot
	);
	QCOMPARE(session->m_observations[0].m_transcript, QStringLiteral("Attached note"));
}

void SessionTest::finalizationWaitsForCaptureAndTranscriptionSettlement()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	const auto toggle = fixture.m_controller->execute(fixture.toggle());
	QVERIFY(toggle.m_accepted);
	const QString recordingJob = fixture.m_activeRecordingJob;
	const auto shot = fixture.m_controller->execute(fixture.capture());
	QVERIFY(shot.m_accepted);
	const QString captureJob = shot.m_payload.value(QStringLiteral("jobId")).toString();
	const auto stop = fixture.m_controller->execute(fixture.toggle());
	QVERIFY(stop.m_accepted);
	QVERIFY(fixture.m_controller->execute(fixture.end()).m_accepted);
	auto* session = fixture.m_store.session(
		fixture.activeKey().isEmpty() ? QStringLiteral("demo/2026-12-28-001") : fixture.activeKey()
	);
	QVERIFY(session);
	QCOMPARE(session->m_status, deck::SessionStatus::Finalizing);

	QImage image(3, 3, QImage::Format_RGB32);
	image.fill(Qt::cyan);
	fixture.m_controller->completeCapture(captureJob, image, QString());
	QVERIFY(fixture.m_store.waitForWrites());
	QCOMPARE(session->m_status, deck::SessionStatus::Finalizing);
	fixture.m_controller->completeRecording(recordingJob, true, QString());
	QCOMPARE(fixture.m_transcriptions.size(), 1);
	const QString transcriptionJob = fixture.m_transcriptions.firstKey();
	fixture.m_controller->completeTranscription(
		transcriptionJob, deck::TranscriptResult{}, QStringLiteral("Model unavailable")
	);
	QCOMPARE(session->m_status, deck::SessionStatus::Complete);
	QCOMPARE(session->m_observations[0].m_transcriptStatus, QStringLiteral("failed"));

	deck::Command retry;
	retry.m_requestId = QStringLiteral("retry-1");
	retry.m_type = deck::CommandType::RetryTranscription;
	retry.m_project = QStringLiteral("demo");
	retry.m_sessionId = session->m_id;
	retry.m_observationId = QStringLiteral("001");
	const auto retryResult = fixture.m_controller->execute(retry);
	QVERIFY(retryResult.m_accepted);
	QCOMPARE(
		retryResult.m_payload.value(QStringLiteral("status")).toString(), QStringLiteral("queued")
	);
	QCOMPARE(session->m_status, deck::SessionStatus::Finalizing);
	QCOMPARE(fixture.m_transcriptions.size(), 2);
	const QString retryJob = fixture.m_transcriptions.lastKey();
	QVERIFY(retryJob != transcriptionJob);
	deck::TranscriptResult recovered;
	recovered.m_text = QStringLiteral("Recovered speech");
	recovered.m_language = QStringLiteral("en");
	fixture.m_controller->completeTranscription(retryJob, recovered, QString());
	QCOMPARE(session->m_status, deck::SessionStatus::Complete);
	QCOMPARE(session->m_observations[0].m_transcript, QStringLiteral("Recovered speech"));
	QVERIFY(session->m_completedAt.startsWith(QStringLiteral("2026-12-28T")));

	const auto idempotent = fixture.m_controller->execute(retry);
	QVERIFY(idempotent.m_stale);
	QCOMPARE(fixture.m_transcriptions.size(), 2);
}

void SessionTest::recordingFailureAndRetryKeepEvidence()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	QVERIFY(fixture.m_controller->execute(fixture.toggle()).m_accepted);
	const QString failedJob = fixture.m_activeRecordingJob;
	fixture.m_controller->completeRecording(failedJob, false, QStringLiteral("No microphone"));
	auto* session = fixture.m_controller->activeSession();
	QVERIFY(session);
	QCOMPARE(session->m_observations[0].m_recordingStatus, QStringLiteral("failed"));
	QCOMPARE(session->m_observations[0].m_transcriptStatus, QStringLiteral("none"));
	QCOMPARE(session->m_observations[0].m_recordingError, QStringLiteral("No microphone"));
	QVERIFY(fixture.m_transcriptions.isEmpty());

	const auto second =
		fixture.m_controller->execute(fixture.toggle(deck::ObservationKind::Positive));
	QVERIFY(second.m_accepted);
	QVERIFY(fixture.m_controller->execute(fixture.end()).m_accepted);
	QCOMPARE(session->m_status, deck::SessionStatus::Finalizing);
	const QString secondJob = fixture.m_activeRecordingJob;
	fixture.m_controller->completeRecording(secondJob, true, QString());
	QCOMPARE(fixture.m_transcriptions.size(), 1);
	fixture.m_controller->completeTranscription(
		fixture.m_transcriptions.firstKey(),
		deck::TranscriptResult{QStringLiteral("Works"), QStringLiteral("en"), {}},
		QString()
	);
	QCOMPARE(session->m_status, deck::SessionStatus::Complete);
	QCOMPARE(session->m_observations[1].m_kind, deck::ObservationKind::Positive);
	QCOMPARE(session->m_observations[1].m_transcriptStatus, QStringLiteral("saved"));
}

void SessionTest::audioOnlyProducesNoScreenshots()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	QVERIFY(fixture.m_controller->execute(fixture.toggle()).m_accepted);
	const QString recordingJob = fixture.m_activeRecordingJob;
	fixture.m_controller->completeRecording(recordingJob, true, QString());
	QCOMPARE(fixture.m_transcriptions.size(), 1);
	deck::TranscriptResult transcript;
	transcript.m_text = QStringLiteral("Audio only");
	transcript.m_language = QStringLiteral("en");
	fixture.m_controller->completeTranscription(
		fixture.m_transcriptions.firstKey(), transcript, QString()
	);
	auto* session = fixture.m_controller->activeSession();
	QVERIFY(session);
	QCOMPARE(session->m_observations.size(), 1);
	QVERIFY(session->m_observations[0].m_screenshots.isEmpty());
	QCOMPARE(session->m_observations[0].m_transcript, QStringLiteral("Audio only"));
	QCOMPARE(session->m_observations[0].m_recordingStatus, QStringLiteral("saved"));
	QVERIFY(fixture.m_controller->execute(fixture.end()).m_accepted);
	QCOMPARE(session->m_status, deck::SessionStatus::Complete);
}

void SessionTest::failedCaptureWithSuccessfulSpeechKeepsBoth()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	QVERIFY(fixture.m_controller->execute(fixture.toggle()).m_accepted);
	const QString recordingJob = fixture.m_activeRecordingJob;
	const auto shot = fixture.m_controller->execute(fixture.capture());
	QVERIFY(shot.m_accepted);
	fixture.m_controller->completeCapture(
		shot.m_payload.value(QStringLiteral("jobId")).toString(),
		QImage(),
		QStringLiteral("No display")
	);
	fixture.m_controller->completeRecording(recordingJob, true, QString());
	QCOMPARE(fixture.m_transcriptions.size(), 1);
	deck::TranscriptResult transcript;
	transcript.m_text = QStringLiteral("Speech survived");
	fixture.m_controller->completeTranscription(
		fixture.m_transcriptions.firstKey(), transcript, QString()
	);
	auto* session = fixture.m_controller->activeSession();
	QVERIFY(session);
	QCOMPARE(session->m_observations[0].m_screenshots[0].m_status, QStringLiteral("failed"));
	QCOMPARE(session->m_observations[0].m_screenshots[0].m_error, QStringLiteral("No display"));
	QCOMPARE(session->m_observations[0].m_transcriptStatus, QStringLiteral("saved"));
	QCOMPARE(session->m_observations[0].m_transcript, QStringLiteral("Speech survived"));
}

void SessionTest::reverseTranscriptionCompletionsKeepOwnership()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	QVERIFY(fixture.m_controller->execute(fixture.toggle()).m_accepted);
	const QString firstRecording = fixture.m_activeRecordingJob;
	fixture.m_controller->completeRecording(firstRecording, true, QString());
	QCOMPARE(fixture.m_transcriptions.size(), 1);
	const QString firstTranscription = fixture.m_transcriptions.firstKey();

	QVERIFY(
		fixture.m_controller->execute(fixture.toggle(deck::ObservationKind::Positive)).m_accepted
	);
	const QString secondRecording = fixture.m_activeRecordingJob;
	QVERIFY(secondRecording != firstRecording);
	fixture.m_controller->completeRecording(secondRecording, true, QString());
	QCOMPARE(fixture.m_transcriptions.size(), 2);
	const QString secondTranscription = fixture.m_transcriptions.lastKey();
	QVERIFY(secondTranscription != firstTranscription);

	deck::TranscriptResult secondResult;
	secondResult.m_text = QStringLiteral("Second");
	deck::TranscriptResult firstResult;
	firstResult.m_text = QStringLiteral("First");
	fixture.m_controller->completeTranscription(secondTranscription, secondResult, QString());
	fixture.m_controller->completeTranscription(firstTranscription, firstResult, QString());
	auto* session = fixture.m_controller->activeSession();
	QVERIFY(session);
	QCOMPARE(session->m_observations.size(), 2);
	QCOMPARE(session->m_observations[0].m_transcript, QStringLiteral("First"));
	QCOMPARE(session->m_observations[0].m_kind, deck::ObservationKind::Observation);
	QCOMPARE(session->m_observations[1].m_transcript, QStringLiteral("Second"));
	QCOMPARE(session->m_observations[1].m_kind, deck::ObservationKind::Positive);
	// A duplicate late completion cannot overwrite the stored transcript.
	deck::TranscriptResult late;
	late.m_text = QStringLiteral("Late");
	fixture.m_controller->completeTranscription(firstTranscription, late, QString());
	QCOMPARE(session->m_observations[0].m_transcript, QStringLiteral("First"));
}

void SessionTest::drawAndSaveCommitsMarkedRevisionAndSurvivesReopen()
{
	Fixture fixture;
	QCoreApplication::processEvents();
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	QImage original(64, 48, QImage::Format_ARGB32_Premultiplied);
	original.fill(Qt::white);
	QString editJob;
	QImage editOriginal;
	QObject::connect(
		fixture.m_controller.get(),
		&deck::SessionController::imageEditRequested,
		[&editJob, &editOriginal](const QString& jobId, const QImage& image)
		{
			editJob = jobId;
			editOriginal = image;
		}
	);
	deck::Command draw;
	draw.m_requestId = QStringLiteral("draw-1");
	draw.m_type = deck::CommandType::DrawAndSave;
	draw.m_project = QStringLiteral("demo");
	const auto accepted = fixture.m_controller->execute(draw);
	QVERIFY(accepted.m_accepted);
	const QString jobId = accepted.m_payload.value(QStringLiteral("jobId")).toString();
	fixture.m_controller->completeCapture(jobId, original, QString());
	QCOMPARE(editJob, jobId);
	QCOMPARE(editOriginal.size(), original.size());
	QString error;
	auto* session = fixture.m_controller->activeSession();
	QVERIFY(session);
	QCOMPARE(session->m_observations[0].m_screenshots[0].m_status, QStringLiteral("pending"));
	QVERIFY(!QFileInfo::exists(fixture.m_store.absoluteMediaPath(
		*session, session->m_observations[0].m_screenshots[0].m_path
	)));

	deck::Stroke stroke;
	stroke.m_color = QColor(Qt::red);
	stroke.m_width = 5;
	stroke.m_points = {QPointF(10, 10), QPointF(40, 30)};
	const QImage rendered = deck::StrokeRenderer::renderImage(original, {stroke});
	fixture.m_controller->completeEditedCapture(jobId, {stroke}, rendered);
	QVERIFY(fixture.m_store.waitForWrites());
	const auto& shot = session->m_observations[0].m_screenshots[0];
	QCOMPARE(shot.m_status, QStringLiteral("saved"));
	QCOMPARE(shot.m_revision, 1);
	QCOMPARE(shot.m_path, QStringLiteral("screenshots/001.marked.png"));
	QCOMPARE(shot.m_originalPath, QStringLiteral("screenshots/001.original.png"));
	QCOMPARE(shot.m_strokesPath, QStringLiteral("screenshots/001.strokes.json"));
	QVERIFY(QFileInfo::exists(fixture.m_store.absoluteMediaPath(*session, shot.m_originalPath)));
	QVERIFY(QFileInfo::exists(fixture.m_store.absoluteMediaPath(*session, shot.m_path)));
	QVERIFY(QFileInfo::exists(fixture.m_store.absoluteMediaPath(*session, shot.m_strokesPath)));
	QCOMPARE(
		QImage(fixture.m_store.absoluteMediaPath(*session, shot.m_originalPath)).pixelColor(0, 0),
		QColor(Qt::white)
	);
	QCOMPARE(
		QImage(fixture.m_store.absoluteMediaPath(*session, shot.m_path)).pixelColor(10, 10),
		QColor(Qt::red)
	);
	QFile sidecar(fixture.m_store.absoluteMediaPath(*session, shot.m_strokesPath));
	QVERIFY(sidecar.open(QIODevice::ReadOnly));
	const auto strokes = deck::strokesDocumentFromJson(sidecar.readAll(), &error);
	QVERIFY2(error.isEmpty(), qPrintable(error));
	QCOMPARE(strokes.size(), 1);
	QCOMPARE(strokes.at(0).m_points.at(1), QPointF(40, 30));
	QVERIFY(fixture.m_controller->execute(fixture.end()).m_accepted);
	QCOMPARE(session->m_status, deck::SessionStatus::Complete);
	const QString statePath =
		QDir(fixture.m_store.directoryFor(*session)).filePath(QStringLiteral("session.json"));
	QFile stateFile(statePath);
	QVERIFY(stateFile.open(QIODevice::ReadOnly));
	const auto reloaded =
		deck::SessionState::fromJson(QJsonDocument::fromJson(stateFile.readAll()).object());
	QCOMPARE(reloaded.m_observations[0].m_screenshots[0].m_path, shot.m_path);
	QCOMPARE(reloaded.m_observations[0].m_screenshots[0].m_originalPath, shot.m_originalPath);
	QCOMPARE(reloaded.m_observations[0].m_screenshots[0].m_strokesPath, shot.m_strokesPath);
	QCOMPARE(reloaded.m_observations[0].m_screenshots[0].m_revision, 1);
}

void SessionTest::cancelledDrawDropsOnlyDraftAndKeepsIdsUnique()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	QImage original(32, 24, QImage::Format_ARGB32_Premultiplied);
	original.fill(Qt::white);
	QString editJob;
	QObject::connect(
		fixture.m_controller.get(),
		&deck::SessionController::imageEditRequested,
		[&editJob](const QString& jobId, const QImage&)
		{
			editJob = jobId;
		}
	);
	deck::Command draw;
	draw.m_type = deck::CommandType::DrawAndSave;
	draw.m_project = QStringLiteral("demo");
	const auto first = fixture.m_controller->execute(draw);
	QVERIFY(first.m_accepted);
	const QString firstJob = first.m_payload.value(QStringLiteral("jobId")).toString();
	fixture.m_controller->completeCapture(firstJob, original, QString());
	QCOMPARE(editJob, firstJob);
	QVERIFY(!editJob.isEmpty());
	auto* session = fixture.m_controller->activeSession();
	QVERIFY(session);
	QCOMPARE(session->m_observations.size(), 1);
	fixture.m_controller->cancelCapture(firstJob);
	QVERIFY(session->m_observations.isEmpty());

	const auto second = fixture.m_controller->execute(draw);
	QVERIFY(second.m_accepted);
	QCOMPARE(second.m_payload.value(QStringLiteral("id")).toString(), QStringLiteral("002"));
	fixture.m_controller->cancelCapture(second.m_payload.value(QStringLiteral("jobId")).toString());
	QVERIFY(session->m_observations.isEmpty());
	QVERIFY(fixture.m_controller->execute(fixture.end()).m_accepted);
	QCOMPARE(session->m_status, deck::SessionStatus::Complete);
}

void SessionTest::idempotentRequestIdsDoNotRetoggle()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	deck::Command first;
	first.m_requestId = QStringLiteral("press-1");
	first.m_type = deck::CommandType::ToggleNote;
	first.m_kind = deck::ObservationKind::Observation;
	const auto accepted = fixture.m_controller->execute(first);
	QVERIFY(accepted.m_accepted);
	const auto retried = fixture.m_controller->execute(first);
	QVERIFY(retried.m_stale);
	QCOMPARE(fixture.m_starts.size(), 1);
	auto* session = fixture.m_controller->activeSession();
	QVERIFY(session);
	QCOMPARE(session->m_observations.size(), 1);
	QCOMPARE(session->m_observations[0].m_recordingStatus, QStringLiteral("recording"));

	deck::Command second;
	second.m_requestId = QStringLiteral("press-2");
	second.m_type = deck::CommandType::ToggleNote;
	second.m_kind = deck::ObservationKind::Observation;
	const auto stopped = fixture.m_controller->execute(second);
	QVERIFY(stopped.m_accepted);
	QCOMPARE(stopped.m_payload.value(QStringLiteral("recording")).toBool(), false);
	QCOMPARE(fixture.m_stops.size(), 1);
	QCOMPARE(session->m_observations[0].m_kind, deck::ObservationKind::Observation);
}

void SessionTest::projectStoreValidationAndLegacyIsolation()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QDir root(temporary.path());
	QDir(root).mkpath(QStringLiteral("legacy/config"));
	QDir(root).mkpath(QStringLiteral("native"));
	const QJsonObject projects{
		{QStringLiteral("demo"), projectObject(QStringLiteral("Demo"), QStringLiteral("../repo"))}
	};
	const QString legacyPath =
		writeConfig(QDir(root.filePath(QStringLiteral("legacy/config"))), projects);
	QFile legacyOutput(
		QDir(root.filePath(QStringLiteral("legacy/config"))).filePath(QStringLiteral("config.json"))
	);
	QVERIFY(legacyOutput.open(QIODevice::ReadOnly));
	QJsonObject legacyObject = QJsonDocument::fromJson(legacyOutput.readAll()).object();
	legacyOutput.close();
	legacyObject.insert(QStringLiteral("outputDir"), QStringLiteral("../playtests"));
	QFile rewritten(legacyPath);
	QVERIFY(rewritten.open(QIODevice::WriteOnly));
	rewritten.write(QJsonDocument(legacyObject).toJson());
	rewritten.close();

	deck::ProjectStore store;
	QString error;
	QVERIFY2(store.load(legacyPath, &error), qPrintable(error));
	QCOMPARE(
		store.project(QStringLiteral("demo"))->m_repo,
		QDir::cleanPath(root.filePath(QStringLiteral("legacy/repo")))
	);
	QCOMPARE(
		store.outputDirectory(), QDir::cleanPath(root.filePath(QStringLiteral("legacy/playtests")))
	);

	deck::ProjectStore native;
	QVERIFY2(
		native.loadLegacy(legacyPath, root.filePath(QStringLiteral("native")), &error),
		qPrintable(error)
	);
	QCOMPARE(
		native.outputDirectory(), QDir::cleanPath(root.filePath(QStringLiteral("native/sessions")))
	);
	QCOMPARE(native.legacyOutputDirectory(), store.outputDirectory());
	QVERIFY(native.outputDirectory() != native.legacyOutputDirectory());
	QVERIFY(QFileInfo::exists(native.configPath()));
	QCOMPARE(
		native.project(QStringLiteral("demo"))->m_repo,
		QDir::cleanPath(root.filePath(QStringLiteral("legacy/repo")))
	);
	QVERIFY(deck::ProjectStore::validId(QStringLiteral("demo-1")));
	QVERIFY(!deck::ProjectStore::validId(QStringLiteral("Demo")));
	QVERIFY(!deck::ProjectStore::validId(QStringLiteral("../bad")));

	const QString badConfig = QDir(root.path()).filePath(QStringLiteral("bad.json"));
	{
		QJsonObject bad;
		bad.insert(QStringLiteral("projects"), projects);
		QJsonObject recording;
		recording.insert(QStringLiteral("maxSeconds"), 0);
		bad.insert(QStringLiteral("recording"), recording);
		QFile file(badConfig);
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write(QJsonDocument(bad).toJson());
	}
	deck::ProjectStore invalid;
	QVERIFY(!invalid.load(badConfig, &error));
	QCOMPARE(error, QStringLiteral("maxSeconds must be 1-3600"));
}

void SessionTest::projectBoundariesPersist()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QJsonObject projects{{QStringLiteral("demo"), projectObject(QStringLiteral("Demo"))}};
	const QDir root(temporary.path());
	const QString configPath = writeConfig(root, projects);
	deck::ProjectStore store;
	QString error;
	QVERIFY2(store.load(configPath, &error), qPrintable(error));
	deck::CaptureBoundaryConfig boundary;
	boundary.m_sourceKind = QStringLiteral("window");
	boundary.m_sourceHint = QStringLiteral("Demo Window");
	boundary.m_pixelWidth = 800;
	boundary.m_pixelHeight = 600;
	boundary.m_scale = 1.5;
	boundary.m_rectangle = QRect(10, 20, 300, 200);
	QVERIFY(boundary.isValid());
	store.setBoundary(QStringLiteral("demo"), boundary);
	QVERIFY2(store.save(&error), qPrintable(error));

	deck::ProjectStore reloaded;
	QVERIFY2(reloaded.load(configPath, &error), qPrintable(error));
	const auto loaded = reloaded.boundary(QStringLiteral("demo"));
	QVERIFY(loaded.has_value());
	QCOMPARE(loaded->m_sourceKind, QStringLiteral("window"));
	QCOMPARE(loaded->m_sourceHint, QStringLiteral("Demo Window"));
	QCOMPARE(loaded->m_rectangle, QRect(10, 20, 300, 200));
	QCOMPARE(loaded->m_scale, 1.5);
	boundary.m_rectangle = QRect(10, 20, 801, 200);
	QVERIFY(!boundary.isValid());
}

void SessionTest::sessionStoreSingleWriterLock()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QJsonObject projects{{QStringLiteral("demo"), projectObject(QStringLiteral("Demo"))}};
	const QDir root(temporary.path());
	const QString configPath = writeConfig(root, projects);
	deck::ProjectStore projectsStore;
	QString error;
	QVERIFY2(projectsStore.load(configPath, &error), qPrintable(error));
	deck::SessionStore first;
	QVERIFY2(first.setOutputDirectory(projectsStore.outputDirectory(), &error), qPrintable(error));
	QVERIFY2(first.acquireWriterLock(&error), qPrintable(error));
	QVERIFY(first.writerLockHeld());
	deck::SessionStore second;
	QVERIFY2(second.setOutputDirectory(projectsStore.outputDirectory(), &error), qPrintable(error));
	QVERIFY(!second.acquireWriterLock(&error));
	QVERIFY(!error.isEmpty());
	QVERIFY(!second.writerLockHeld());
	first.releaseWriterLock();
	QVERIFY2(second.acquireWriterLock(&error), qPrintable(error));
	QVERIFY(second.writerLockHeld());
}

void SessionTest::recoveryRepairsPendingWorkAndLeavesLegacyUntouched()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QDir root(temporary.path());
	const QJsonObject projects{{QStringLiteral("demo"), projectObject(QStringLiteral("Demo"))}};
	const QString configPath = writeConfig(root, projects);
	deck::ProjectStore projectsStore;
	QString error;
	QVERIFY2(projectsStore.load(configPath, &error), qPrintable(error));

	const QDir sessionDir(
		QDir(projectsStore.outputDirectory()).filePath(QStringLiteral("demo/2026-12-27-001"))
	);
	QVERIFY(QDir().mkpath(sessionDir.filePath(QStringLiteral("screenshots"))));
	QVERIFY(QDir().mkpath(sessionDir.filePath(QStringLiteral("audio"))));
	QFile partialPng(sessionDir.filePath(QStringLiteral("screenshots/001-001.png")));
	QVERIFY(partialPng.open(QIODevice::WriteOnly));
	partialPng.write(QByteArray(16, 'x'));
	partialPng.close();
	QFile audio(sessionDir.filePath(QStringLiteral("audio/001.wav")));
	QVERIFY(audio.open(QIODevice::WriteOnly));
	audio.write(QByteArray(100, 'w'));
	audio.close();
	const QJsonObject sessionObject{
		{QStringLiteral("schema"), 3},
		{QStringLiteral("project"), QStringLiteral("demo")},
		{QStringLiteral("id"), QStringLiteral("2026-12-27-001")},
		{QStringLiteral("label"), QStringLiteral("Demo")},
		{QStringLiteral("startedAt"), QStringLiteral("2026-12-27T00:00:00.000Z")},
		{QStringLiteral("status"), QStringLiteral("active")},
		{QStringLiteral("gitStatus"), QStringLiteral("pending")},
		{QStringLiteral("observations"),
		 QJsonArray{QJsonObject{
			 {QStringLiteral("id"), QStringLiteral("001")},
			 {QStringLiteral("sequence"), 1},
			 {QStringLiteral("kind"), QStringLiteral("observation")},
			 {QStringLiteral("capturedAt"), QStringLiteral("2026-12-27T00:01:00.000Z")},
			 {QStringLiteral("screenshots"),
			  QJsonArray{
				  QJsonObject{
					  {QStringLiteral("id"), QStringLiteral("media-0001")},
					  {QStringLiteral("kind"), QStringLiteral("screenshot")},
					  {QStringLiteral("capturedAt"), QStringLiteral("2026-12-27T00:01:00.000Z")},
					  {QStringLiteral("screenshot"), QStringLiteral("screenshots/001-001.png")},
					  {QStringLiteral("screenshotStatus"), QStringLiteral("pending")}
				  },
				  QJsonObject{
					  {QStringLiteral("id"), QStringLiteral("media-0002")},
					  {QStringLiteral("kind"), QStringLiteral("screenshot")},
					  {QStringLiteral("capturedAt"), QStringLiteral("2026-12-27T00:01:01.000Z")},
					  {QStringLiteral("screenshot"), QStringLiteral("screenshots/001-002.png")},
					  {QStringLiteral("screenshotStatus"), QStringLiteral("pending")}
				  }
			  }},
			 {QStringLiteral("gitStatus"), QStringLiteral("pending")},
			 {QStringLiteral("recordingStatus"), QStringLiteral("recording")},
			 {QStringLiteral("audio"), QStringLiteral("audio/001.wav")},
			 {QStringLiteral("transcriptStatus"), QStringLiteral("waiting")}
		 }}},
		{QStringLiteral("pendingJobs"),
		 QJsonArray{
			 QJsonObject{
				 {QStringLiteral("id"), QStringLiteral("job-0001")},
				 {QStringLiteral("kind"), QStringLiteral("capture")},
				 {QStringLiteral("observationId"), QStringLiteral("001")},
				 {QStringLiteral("screenshotId"), QStringLiteral("media-0001")},
				 {QStringLiteral("status"), QStringLiteral("pending")}
			 },
			 QJsonObject{
				 {QStringLiteral("id"), QStringLiteral("job-0002")},
				 {QStringLiteral("kind"), QStringLiteral("capture")},
				 {QStringLiteral("observationId"), QStringLiteral("001")},
				 {QStringLiteral("screenshotId"), QStringLiteral("media-0002")},
				 {QStringLiteral("status"), QStringLiteral("pending")}
			 }
		 }}
	};
	{
		QFile file(sessionDir.filePath(QStringLiteral("session.json")));
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write(QJsonDocument(sessionObject).toJson());
	}
	const QString legacyDir =
		QDir(projectsStore.outputDirectory()).filePath(QStringLiteral("demo/2026-12-26-001"));
	QVERIFY(QDir().mkpath(legacyDir));
	const QByteArray legacyBytes = QByteArrayLiteral(
		"{\"schema\":1,\"project\":\"demo\",\"id\":\"2026-12-26-001\",\"observations\":[]}"
	);
	{
		QFile file(QDir(legacyDir).filePath(QStringLiteral("session.json")));
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write(legacyBytes);
	}
	const QString futureDir =
		QDir(projectsStore.outputDirectory()).filePath(QStringLiteral("demo/2026-12-28-001"));
	QVERIFY(QDir().mkpath(futureDir));
	const QByteArray futureBytes = QByteArrayLiteral(
		"{\"schema\":4,\"project\":\"demo\",\"id\":\"2026-12-28-001\",\"observations\":[]}"
	);
	{
		QFile file(QDir(futureDir).filePath(QStringLiteral("session.json")));
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write(futureBytes);
	}

	deck::SessionStore store;
	QVERIFY2(store.setOutputDirectory(projectsStore.outputDirectory(), &error), qPrintable(error));
	QVERIFY2(store.acquireWriterLock(&error), qPrintable(error));
	QVERIFY2(store.recover(QStringLiteral("2026-12-27T01:00:00.000Z"), &error), qPrintable(error));
	const auto* recovered = store.session(QStringLiteral("demo/2026-12-27-001"));
	QVERIFY(recovered);
	QCOMPARE(recovered->m_status, deck::SessionStatus::Finalizing);
	QCOMPARE(recovered->m_endedAt, QStringLiteral("2026-12-27T01:00:00.000Z"));
	QCOMPARE(recovered->m_gitStatus, QStringLiteral("unavailable"));
	const auto& observation = recovered->m_observations[0];
	QCOMPARE(observation.m_screenshots[0].m_status, QStringLiteral("saved"));
	QCOMPARE(observation.m_screenshots[1].m_status, QStringLiteral("failed"));
	QVERIFY(observation.m_screenshots[1].m_error.contains(QStringLiteral("interrupted")));
	QCOMPARE(observation.m_gitStatus, QStringLiteral("unavailable"));
	QCOMPARE(observation.m_recordingStatus, QStringLiteral("interrupted"));
	QVERIFY(observation.m_audioAvailable);
	QCOMPARE(observation.m_transcriptStatus, QStringLiteral("none"));
	QVERIFY(store.session(QStringLiteral("demo/2026-12-26-001")) == nullptr);
	QVERIFY(store.session(QStringLiteral("demo/2026-12-28-001")) == nullptr);
	QFile legacyFile(QDir(legacyDir).filePath(QStringLiteral("session.json")));
	QVERIFY(legacyFile.open(QIODevice::ReadOnly));
	QCOMPARE(legacyFile.readAll(), legacyBytes);
	QFile futureFile(QDir(futureDir).filePath(QStringLiteral("session.json")));
	QVERIFY(futureFile.open(QIODevice::ReadOnly));
	QCOMPARE(futureFile.readAll(), futureBytes);
	QVERIFY(!QFileInfo::exists(QDir(legacyDir).filePath(QStringLiteral("REPORT.md"))));
	QVERIFY(!QFileInfo::exists(QDir(futureDir).filePath(QStringLiteral("REPORT.md"))));
}

void SessionTest::recoveryPreservesPreviousStateOnWriteFailure()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QJsonObject projects{{QStringLiteral("demo"), projectObject(QStringLiteral("Demo"))}};
	const QDir root(temporary.path());
	const QString configPath = writeConfig(root, projects);
	deck::ProjectStore projectsStore;
	QString error;
	QVERIFY2(projectsStore.load(configPath, &error), qPrintable(error));
	deck::SessionStore store;
	QVERIFY2(store.setOutputDirectory(projectsStore.outputDirectory(), &error), qPrintable(error));
	QVERIFY2(store.acquireWriterLock(&error), qPrintable(error));
	QVERIFY2(store.recover(QStringLiteral("2026-12-27T00:00:00.000Z"), &error), qPrintable(error));

	deck::SessionController controller(&projectsStore, &store);
	deck::Command start;
	start.m_type = deck::CommandType::StartSession;
	start.m_project = QStringLiteral("demo");
	QVERIFY(controller.execute(start).m_accepted);
	const QString key = controller.activeSession()->key();
	const QString path =
		QDir(store.directoryFor(QStringLiteral("demo"), controller.activeSession()->m_id))
			.filePath(QStringLiteral("session.json"));
	QFile before(path);
	QVERIFY(before.open(QIODevice::ReadOnly));
	const QByteArray validBytes = before.readAll();
	before.close();

	store.setAtomicWriter(
		[](const QString&, const QByteArray&, QString* writerError)
		{
			if (writerError)
			{
				*writerError = QStringLiteral("Simulated disk full");
			}
			return false;
		}
	);
	deck::Command capture;
	capture.m_type = deck::CommandType::CaptureScreenshot;
	capture.m_kind = deck::ObservationKind::Screenshot;
	const auto failed = controller.execute(capture);
	QVERIFY(failed.m_accepted);
	// Acceptance still succeeds in memory; the failed commit must leave the previous file intact.
	QFile after(path);
	QVERIFY(after.open(QIODevice::ReadOnly));
	QCOMPARE(after.readAll(), validBytes);
	const auto* session = store.session(key);
	QVERIFY(session);
	QVERIFY(session->m_observations.size() == 1);
	QVERIFY(store.saveState(*session, &error) == false);
	QCOMPARE(error, QStringLiteral("Simulated disk full"));
}

void SessionTest::gitProviderReportsMissingGitExplicitly()
{
	deck::GitMetadataProvider provider;
	provider.setExecutable(QStringLiteral("definitely-not-a-real-git-executable-xyz"));
	provider.setTimeoutMs(500);
	QSignalSpy spy(&provider, &deck::GitMetadataProvider::snapshotCompleted);
	QVariantMap captured;
	provider.snapshot(
		QStringLiteral("some/repo"),
		[&captured](const deck::GitSnapshotResult& result)
		{
			captured.insert(QStringLiteral("available"), result.available());
			captured.insert(QStringLiteral("error"), result.m_error);
		}
	);
	QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 3000);
	QCOMPARE(captured.value(QStringLiteral("available")).toBool(), false);
	QVERIFY(captured.value(QStringLiteral("error")).toString().contains(QStringLiteral("Git")));
}

void SessionTest::projectStoreEnsuresDefaultProject()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QDir root(temporary.path());
	const QString configPath = writeConfig(root, QJsonObject());
	deck::ProjectStore store;
	QString error;
	QVERIFY2(store.load(configPath, &error), qPrintable(error));
	QVERIFY(store.projects().isEmpty());
	store.ensureDefaultProject();
	const auto project = store.project(QStringLiteral("demo"));
	QVERIFY(project.has_value());
	QCOMPARE(project->m_label, QStringLiteral("Demo"));
	QVERIFY2(store.save(&error), qPrintable(error));
	deck::ProjectStore reloaded;
	QVERIFY2(reloaded.load(configPath, &error), qPrintable(error));
	QVERIFY(reloaded.project(QStringLiteral("demo")).has_value());
	QVERIFY(QDir(root).mkpath(QStringLiteral("custom")));
	QJsonObject custom;
	custom.insert(QStringLiteral("other"), projectObject(QStringLiteral("Other")));
	const QString customPath = writeConfig(QDir(root.filePath(QStringLiteral("custom"))), custom);
	deck::ProjectStore customStore;
	QVERIFY2(customStore.load(customPath, &error), qPrintable(error));
	customStore.ensureDefaultProject();
	QVERIFY(customStore.project(QStringLiteral("other")).has_value());
	QVERIFY(!customStore.project(QStringLiteral("demo")).has_value());
}

QTEST_MAIN(SessionTest)
