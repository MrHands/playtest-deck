#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSemaphore>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTextStream>

#include "gitmetadataprovider.hpp"
#include "projectstore.hpp"
#include "sessioncontroller.hpp"
#include "sessionreader.hpp"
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
		explicit Fixture(bool autoGit = false, bool emptyProjects = false)
		{
			const bool ok = m_temporary.isValid();
			Q_UNUSED(ok);
			QJsonObject projects;
			if (!emptyProjects)
			{
				projects.insert(QStringLiteral("demo"), projectObject(QStringLiteral("Demo")));
				projects.insert(QStringLiteral("other"), projectObject(QStringLiteral("Other")));
			}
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
	QVERIFY(
		QFileInfo::exists(fixture.m_store.directoryFor(
			QStringLiteral("demo"),
			QStringLiteral("2026-12-28-001") + QStringLiteral("/session.json")
		))
	);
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
	const QImage firstSaved(
		fixture.m_store.absoluteMediaPath(*session, one.m_screenshots[0].m_path)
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
	const auto secondCapture = fixture.m_controller->execute(fixture.capture());
	QVERIFY(secondCapture.m_accepted);
	const QString secondJobId = secondCapture.m_payload.value(QStringLiteral("jobId")).toString();

	QImage image(6, 6, QImage::Format_RGB32);
	image.fill(Qt::green);
	fixture.m_controller->completeCapture(secondJobId, image, QString());
	QVERIFY(fixture.m_store.waitForWrites());
	QCOMPARE(
		fixture.m_store.session(firstKey)->m_observations[0].m_screenshots[0].m_status,
		QStringLiteral("pending")
	);
	fixture.m_controller->completeCapture(jobId, image, QString());
	QVERIFY(fixture.m_store.waitForWrites());

	oldSession = fixture.m_store.session(firstKey);
	QVERIFY(oldSession);
	QCOMPARE(oldSession->m_status, deck::SessionStatus::Complete);
	QCOMPARE(oldSession->m_observations[0].m_screenshots[0].m_status, QStringLiteral("saved"));
	const auto* newSession = fixture.m_store.session(secondKey);
	QVERIFY(newSession);
	QCOMPARE(newSession->m_status, deck::SessionStatus::Active);
	QCOMPARE(newSession->m_observations.size(), 1);
	QCOMPARE(newSession->m_observations[0].m_screenshots[0].m_status, QStringLiteral("saved"));
	QVERIFY(
		QFileInfo::exists(fixture.m_store.absoluteMediaPath(
			*oldSession, oldSession->m_observations[0].m_screenshots[0].m_path
		))
	);
}

void SessionTest::successiveSessionsSettleOwnMediaJobs()
{
	Fixture fixture;
	QMap<QString, QJsonObject> completedSessions;
	for (int index = 0; index < 3; ++index)
	{
		const QString project = index < 2 ? QStringLiteral("demo") : QStringLiteral("other");
		QVERIFY(fixture.m_controller->execute(fixture.start(project)).m_accepted);
		const QString key = fixture.activeKey();
		QVERIFY(fixture.m_controller
					->execute(fixture.toggle(deck::ObservationKind::Observation, project))
					.m_accepted);
		const QString recordingJob = fixture.m_activeRecordingJob;
		const auto capture = fixture.m_controller->execute(
			fixture.capture(deck::ObservationKind::Screenshot, project)
		);
		QVERIFY(capture.m_accepted);
		QVERIFY(fixture.m_controller
					->execute(fixture.toggle(deck::ObservationKind::Observation, project))
					.m_accepted);
		fixture.m_controller->completeRecording(recordingJob, true, QString());
		QCOMPARE(fixture.m_transcriptions.size(), index + 1);
		const QString transcriptionJob = fixture.m_transcriptions.lastKey();
		QVERIFY(fixture.m_controller->execute(fixture.end(project)).m_accepted);

		QImage image(3, 3, QImage::Format_RGB32);
		image.fill(Qt::cyan);
		fixture.m_controller->completeCapture(
			capture.m_payload.value(QStringLiteral("jobId")).toString(), image, QString()
		);
		QVERIFY(fixture.m_store.waitForWrites());
		deck::TranscriptResult result;
		result.m_text = QStringLiteral("Session %1 speech").arg(index);
		result.m_language = QStringLiteral("en");
		fixture.m_controller->completeTranscription(transcriptionJob, result, QString());
		const auto* session = fixture.m_store.session(key);
		QVERIFY(session);
		QCOMPARE(session->m_status, deck::SessionStatus::Complete);
		QCOMPARE(session->m_observations[0].m_recordingStatus, QStringLiteral("saved"));
		QCOMPARE(session->m_observations[0].m_transcript, result.m_text);
		QCOMPARE(session->m_observations[0].m_screenshots[0].m_status, QStringLiteral("saved"));
		for (auto it = completedSessions.constBegin(); it != completedSessions.constEnd(); ++it)
		{
			QCOMPARE(fixture.m_store.session(it.key())->toJson(), it.value());
		}
		completedSessions.insert(key, session->toJson());
	}
}

void SessionTest::recoveredTranscriptionsWithLegacyJobIdsStayWithOwner()
{
	Fixture fixture;
	for (int index = 1; index <= 3; ++index)
	{
		deck::SessionState session;
		session.m_project = QStringLiteral("demo");
		session.m_id = QStringLiteral("2026-12-27-%1").arg(index, 3, 10, QLatin1Char('0'));
		session.m_startedAt = QStringLiteral("2026-12-27T00:00:00.000Z");
		session.m_nextObservationNumber = 2;
		session.m_status =
			index == 1 ? deck::SessionStatus::Complete : deck::SessionStatus::Finalizing;
		deck::Observation observation;
		observation.m_id = QStringLiteral("001");
		observation.m_audioPath = QStringLiteral("audio/001.wav");
		observation.m_recordingStatus = QStringLiteral("saved");
		observation.m_transcriptStatus =
			index == 1 ? QStringLiteral("saved") : QStringLiteral("queued");
		observation.m_transcript = index == 1 ? QStringLiteral("Earlier speech") : QString();
		session.m_observations.append(observation);
		deck::PendingJob job;
		job.m_id = QStringLiteral("job-0002");
		job.m_kind = deck::JobKind::Transcription;
		job.m_status = index == 1 ? QStringLiteral("done") : QStringLiteral("pending");
		job.m_observationId = observation.m_id;
		job.m_audioPath = observation.m_audioPath;
		session.m_pendingJobs.append(job);
		if (index > 1)
		{
			deck::BugDraft draft;
			draft.m_id = QStringLiteral("draft-001");
			deck::TakeRecord take;
			take.m_id = QStringLiteral("job-0003");
			take.m_fieldId = QStringLiteral("comments");
			take.m_status = QStringLiteral("queued");
			take.m_audioPath = QStringLiteral("audio/draft-001-take-001.wav");
			draft.m_takes.append(take);
			session.m_drafts.append(draft);
			job.m_id = QStringLiteral("job-0004");
			job.m_kind = deck::JobKind::DraftTranscription;
			job.m_observationId.clear();
			job.m_draftId = draft.m_id;
			job.m_takeId = take.m_id;
			job.m_audioPath = take.m_audioPath;
			session.m_pendingJobs.append(job);
		}
		QString error;
		QVERIFY2(fixture.m_store.saveState(session, &error), qPrintable(error));
	}
	QString error;
	QVERIFY2(
		fixture.m_store.recover(QStringLiteral("2026-12-28T00:00:00.000Z"), &error),
		qPrintable(error)
	);
	const QString earlierKey = QStringLiteral("demo/2026-12-27-001");
	const QJsonObject earlier = fixture.m_store.session(earlierKey)->toJson();
	fixture.m_controller->resumePendingWork();
	QCOMPARE(fixture.m_transcriptions.size(), 4);
	const auto requests = fixture.m_transcriptions;
	for (auto it = requests.constEnd(); it != requests.constBegin();)
	{
		--it;
		deck::TranscriptResult result;
		result.m_text = it.value().m_sessionKey;
		fixture.m_controller->completeTranscription(it.key(), result, QString());
	}
	for (int index = 2; index <= 3; ++index)
	{
		const QString key =
			QStringLiteral("demo/2026-12-27-%1").arg(index, 3, 10, QLatin1Char('0'));
		const auto* session = fixture.m_store.session(key);
		QVERIFY(session);
		QCOMPARE(session->m_status, deck::SessionStatus::Complete);
		QCOMPARE(session->m_observations[0].m_transcript, key);
		QCOMPARE(session->m_observations.size(), 2);
		QCOMPARE(session->m_observations[1].m_takes[0].m_transcript, key);
		QCOMPARE(session->job(QStringLiteral("job-0002"))->m_status, QStringLiteral("done"));
		QCOMPARE(session->job(QStringLiteral("job-0004"))->m_status, QStringLiteral("done"));
	}
	QCOMPARE(fixture.m_store.session(earlierKey)->toJson(), earlier);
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

void SessionTest::finalizeSaveFailureKeepsRecoverableState()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	QStringList notifications;
	QObject::connect(
		fixture.m_controller.get(),
		&deck::SessionController::notification,
		[&notifications](const QString& text, const QString&)
		{
			notifications.append(text);
		}
	);
	fixture.m_store.setAtomicWriter(
		[](const QString&, const QByteArray&, QString* writerError)
		{
			if (writerError)
			{
				*writerError = QStringLiteral("Simulated disk full");
			}
			return false;
		}
	);
	const auto ended = fixture.m_controller->execute(fixture.end());
	QVERIFY(!ended.m_accepted);
	const auto* session = fixture.m_store.session(QStringLiteral("demo/2026-12-28-001"));
	QVERIFY(session);
	QCOMPARE(session->m_status, deck::SessionStatus::Finalizing);
	QVERIFY(session->m_completedAt.isEmpty());
	QCOMPARE(notifications.size(), 1);
	QVERIFY(notifications.first().contains(QStringLiteral("Save failed")));
}

void SessionTest::bugDraftSaveFailureDoesNotClaimSuccess()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	deck::Command report;
	report.m_type = deck::CommandType::ReportBug;
	report.m_project = QStringLiteral("demo");
	const auto bug = fixture.m_controller->execute(report);
	const QString draftId = bug.m_payload.value(QStringLiteral("draftId")).toString();
	QVERIFY(!draftId.isEmpty());
	const QString captureJob = fixture.m_captures.firstKey();
	QImage image(8, 8, QImage::Format_RGB32);
	image.fill(Qt::red);
	fixture.m_controller->completeCapture(captureJob, image, QString());
	QVERIFY(fixture.m_store.waitForWrites());
	QStringList notifications;
	QObject::connect(
		fixture.m_controller.get(),
		&deck::SessionController::notification,
		[&notifications](const QString& text, const QString&)
		{
			notifications.append(text);
		}
	);
	fixture.m_store.setAtomicWriter(
		[](const QString&, const QByteArray&, QString* writerError)
		{
			if (writerError)
			{
				*writerError = QStringLiteral("Simulated disk full");
			}
			return false;
		}
	);
	deck::Command save;
	save.m_type = deck::CommandType::SaveBug;
	save.m_draftId = draftId;
	const auto failed = fixture.m_controller->execute(save);
	QVERIFY(!failed.m_accepted);
	auto* session = fixture.m_store.session(QStringLiteral("demo/2026-12-28-001"));
	QVERIFY(session);
	QCOMPARE(session->m_observations.size(), 0);
	QVERIFY(session->draft(draftId) != nullptr);
	QVERIFY(!notifications.join(QStringLiteral(" ")).contains(QStringLiteral("saved")));
	fixture.m_store.setAtomicWriter({});
	const auto retried = fixture.m_controller->execute(save);
	QVERIFY(retried.m_accepted);
	session = fixture.m_store.session(QStringLiteral("demo/2026-12-28-001"));
	QVERIFY(session);
	QCOMPARE(session->m_observations.size(), 1);
	QCOMPARE(session->m_observations.first().m_kind, deck::ObservationKind::Bug);
	int savedNotifications = 0;
	for (const QString& text : notifications)
	{
		if (text.contains(QStringLiteral("saved")))
		{
			++savedNotifications;
		}
	}
	QCOMPARE(savedNotifications, 1);
}

void SessionTest::retrySaveCompletesFinalizationOnce()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	QStringList notifications;
	QObject::connect(
		fixture.m_controller.get(),
		&deck::SessionController::notification,
		[&notifications](const QString& text, const QString&)
		{
			notifications.append(text);
		}
	);
	fixture.m_store.setAtomicWriter(
		[](const QString&, const QByteArray&, QString* writerError)
		{
			if (writerError)
			{
				*writerError = QStringLiteral("Simulated disk full");
			}
			return false;
		}
	);
	const auto ended = fixture.m_controller->execute(fixture.end());
	QVERIFY(!ended.m_accepted);
	QVERIFY(fixture.m_controller->retrySavePending());
	QCOMPARE(notifications.size(), 1);
	fixture.m_store.setAtomicWriter({});
	deck::Command retry;
	retry.m_type = deck::CommandType::RetrySave;
	const auto retried = fixture.m_controller->execute(retry);
	QVERIFY(retried.m_accepted);
	QVERIFY(!fixture.m_controller->retrySavePending());
	const auto* session = fixture.m_store.session(QStringLiteral("demo/2026-12-28-001"));
	QVERIFY(session);
	QCOMPARE(session->m_status, deck::SessionStatus::Complete);
	QVERIFY(!session->m_completedAt.isEmpty());
	QCOMPARE(notifications.size(), 2);
	QVERIFY(notifications.at(0).contains(QStringLiteral("Save failed")));
	QVERIFY(notifications.at(1).contains(QStringLiteral("Session saved")));
	const QString statePath =
		QDir(fixture.m_store.directoryFor(*session)).filePath(QStringLiteral("session.json"));
	QFile file(statePath);
	QVERIFY(file.open(QIODevice::ReadOnly));
	const QJsonObject persisted = QJsonDocument::fromJson(file.readAll()).object();
	QCOMPARE(persisted.value(QStringLiteral("status")).toString(), QStringLiteral("complete"));
	QVERIFY(!persisted.value(QStringLiteral("completedAt")).toString().isEmpty());
}

void SessionTest::mediaEditSaveFailureRollsBackAndRetries()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	const auto capture = fixture.m_controller->execute(fixture.capture());
	QVERIFY(capture.m_accepted);
	QImage original(16, 16, QImage::Format_RGB32);
	original.fill(Qt::blue);
	fixture.m_controller->completeCapture(
		capture.m_payload.value(QStringLiteral("jobId")).toString(), original, QString()
	);
	QVERIFY(fixture.m_store.waitForWrites());
	const QString sessionKey = QStringLiteral("demo/2026-12-28-001");
	auto* session = fixture.m_store.session(sessionKey);
	QVERIFY(session);
	QCOMPARE(session->m_observations.size(), 1);
	const QString observationId = session->m_observations.first().m_id;
	const QString screenshotId = session->m_observations.first().m_screenshots.first().m_id;
	const QString originalPath = session->m_observations.first().m_screenshots.first().m_path;
	deck::Stroke stroke;
	stroke.m_color = QColor(Qt::red);
	stroke.m_width = 5;
	stroke.m_points = {QPointF(1, 1), QPointF(10, 10)};
	const QImage rendered = deck::StrokeRenderer::renderImage(original, {stroke});
	fixture.m_store.setAtomicWriter(
		[](const QString&, const QByteArray&, QString* writerError)
		{
			if (writerError)
			{
				*writerError = QStringLiteral("Simulated disk full");
			}
			return false;
		}
	);
	QString editError;
	QVERIFY(!fixture.m_controller->saveExistingScreenshotEdit(
		sessionKey, observationId, screenshotId, {stroke}, rendered, &editError
	));
	QVERIFY(editError.contains(QStringLiteral("Simulated disk full")));
	const auto& rolledBack = session->m_observations.first().m_screenshots.first();
	QCOMPARE(rolledBack.m_revision, 0);
	QCOMPARE(rolledBack.m_path, originalPath);
	QVERIFY(rolledBack.m_originalPath.isEmpty());
	fixture.m_store.setAtomicWriter({});
	QVERIFY(fixture.m_controller->saveExistingScreenshotEdit(
		sessionKey, observationId, screenshotId, {stroke}, rendered, &editError
	));
	const auto& edited = session->m_observations.first().m_screenshots.first();
	QCOMPARE(edited.m_revision, 1);
	QCOMPARE(edited.m_path, QStringLiteral("screenshots/001.marked.png"));
	QVERIFY(QFileInfo::exists(fixture.m_store.absoluteMediaPath(*session, edited.m_path)));
	const QString statePath =
		QDir(fixture.m_store.directoryFor(*session)).filePath(QStringLiteral("session.json"));
	QFile file(statePath);
	QVERIFY(file.open(QIODevice::ReadOnly));
	const QJsonObject persisted = QJsonDocument::fromJson(file.readAll()).object();
	const QJsonArray observations = persisted.value(QStringLiteral("observations")).toArray();
	QCOMPARE(observations.size(), 1);
	QCOMPARE(
		observations.first()
			.toObject()
			.value(QStringLiteral("screenshots"))
			.toArray()
			.first()
			.toObject()
			.value(QStringLiteral("revision"))
			.toInt(),
		1
	);
}

void SessionTest::observationTextSaveFailureRollsBackAndRetries()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	const auto capture = fixture.m_controller->execute(fixture.capture());
	QVERIFY(capture.m_accepted);
	QImage image(8, 8, QImage::Format_RGB32);
	image.fill(Qt::green);
	fixture.m_controller->completeCapture(
		capture.m_payload.value(QStringLiteral("jobId")).toString(), image, QString()
	);
	QVERIFY(fixture.m_store.waitForWrites());
	const QString sessionKey = QStringLiteral("demo/2026-12-28-001");
	auto* session = fixture.m_store.session(sessionKey);
	QVERIFY(session);
	const QString observationId = session->m_observations.first().m_id;
	fixture.m_store.setAtomicWriter(
		[](const QString&, const QByteArray&, QString* writerError)
		{
			if (writerError)
			{
				*writerError = QStringLiteral("Simulated disk full");
			}
			return false;
		}
	);
	QVERIFY(!fixture.m_controller->updateObservationText(
		sessionKey,
		observationId,
		QStringLiteral("Edited transcript"),
		QStringLiteral("Edited comment"),
		QStringLiteral("Edited title")
	));
	auto& rolledBack = session->m_observations.first();
	QVERIFY(rolledBack.m_editedTranscript.isEmpty());
	QVERIFY(rolledBack.m_comments.isEmpty());
	QVERIFY(rolledBack.m_title.isEmpty());
	fixture.m_store.setAtomicWriter({});
	QVERIFY(fixture.m_controller->updateObservationText(
		sessionKey,
		observationId,
		QStringLiteral("Edited transcript"),
		QStringLiteral("Edited comment"),
		QStringLiteral("Edited title")
	));
	auto& updated = session->m_observations.first();
	QCOMPARE(updated.m_editedTranscript, QStringLiteral("Edited transcript"));
	QCOMPARE(updated.m_comments, QStringLiteral("Edited comment"));
	QCOMPARE(updated.m_title, QStringLiteral("Edited title"));
}

void SessionTest::shutdownWaitsForDelayedWritesAndRecovers()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	QSemaphore gate;
	fixture.m_store.setAsyncWriteHook(
		[&gate]()
		{
			gate.acquire();
		}
	);
	const QString pendingPath =
		QDir(fixture.m_store.outputDirectory()).filePath(QStringLiteral("pending.bin"));
	bool wrote = false;
	QString writeError;
	fixture.m_store.writeBytesAsync(
		pendingPath,
		QByteArrayLiteral("payload"),
		[&wrote, &writeError](bool ok, const QString& error)
		{
			wrote = ok;
			writeError = error;
		}
	);
	QCOMPARE(fixture.m_store.pendingWrites(), 1);
	QStringList notifications;
	QObject::connect(
		fixture.m_controller.get(),
		&deck::SessionController::notification,
		[&notifications](const QString& text, const QString&)
		{
			notifications.append(text);
		}
	);
	QVERIFY(!fixture.m_controller->shutdown(50));
	QVERIFY(fixture.m_controller->isShuttingDown());
	const auto rejected = fixture.m_controller->execute(fixture.command(deck::CommandType::Status));
	QCOMPARE(rejected.m_statusCode, 503);
	QVERIFY(notifications.join(QStringLiteral(" "))
				.contains(QStringLiteral("Pending writes did not finish")));
	gate.release();
	QVERIFY(fixture.m_controller->shutdown(2000));
	QVERIFY(fixture.m_store.waitForWrites(500));
	QVERIFY(wrote);
	QVERIFY(writeError.isEmpty());
	QVERIFY(QFileInfo::exists(pendingPath));
	fixture.m_store.setAsyncWriteHook({});
	const auto* session = fixture.m_store.session(QStringLiteral("demo/2026-12-28-001"));
	QVERIFY(session);
	QCOMPARE(session->m_status, deck::SessionStatus::Complete);
	const QString outputDirectory = fixture.m_store.outputDirectory();
	fixture.m_store.releaseWriterLock();
	deck::SessionStore reopened;
	QString error;
	QVERIFY(reopened.setOutputDirectory(outputDirectory, &error));
	QVERIFY2(reopened.acquireWriterLock(&error), qPrintable(error));
	QVERIFY2(
		reopened.recover(QStringLiteral("2026-12-30T00:00:00.000Z"), &error), qPrintable(error)
	);
	const auto* reloaded = reopened.session(QStringLiteral("demo/2026-12-28-001"));
	QVERIFY(reloaded);
	QCOMPARE(reloaded->m_status, deck::SessionStatus::Complete);
	reopened.releaseWriterLock();
}

void SessionTest::projectLifecycleRetiresIdsAndKeepsHistory()
{
	Fixture fixture(false, true);
	QVERIFY(fixture.m_projectsStore.projects().isEmpty());

	deck::ProjectConfig alpha;
	alpha.m_id = QStringLiteral("alpha");
	alpha.m_label = QStringLiteral("Alpha 游戏");
	alpha.m_prompt = QStringLiteral("alpha prompt");
	QVERIFY(fixture.m_controller->createProject(alpha).m_accepted);
	QVERIFY(fixture.m_projectsStore.project(QStringLiteral("alpha")).has_value());

	deck::CaptureBoundaryConfig boundary;
	boundary.m_sourceKind = QStringLiteral("window");
	boundary.m_sourceHint = QStringLiteral("Test Window");
	boundary.m_pixelWidth = 800;
	boundary.m_pixelHeight = 600;
	boundary.m_scale = 1.0;
	boundary.m_rectangle = QRect(10, 20, 300, 200);
	fixture.m_projectsStore.setBoundary(QStringLiteral("alpha"), boundary);
	QString error;
	QVERIFY2(fixture.m_projectsStore.save(&error), qPrintable(error));

	const auto started = fixture.m_controller->execute(fixture.start(QStringLiteral("alpha")));
	QVERIFY(started.m_accepted);
	const auto* active = fixture.m_controller->activeSession();
	QVERIFY(active);
	QCOMPARE(active->m_label, QStringLiteral("Alpha 游戏"));
	QCOMPARE(active->m_projectPrompt, QStringLiteral("alpha prompt"));
	QVERIFY(active->m_hasProjectPrompt);
	const QString sessionDirectory = fixture.m_store.directoryFor(*active);
	QVERIFY(QFileInfo::exists(QDir(sessionDirectory).filePath(QStringLiteral("session.json"))));

	const auto blockedDelete = fixture.m_controller->removeProject(QStringLiteral("alpha"));
	QCOMPARE(blockedDelete.m_statusCode, 409);
	QVERIFY(blockedDelete.m_error.contains(QStringLiteral("active")));
	deck::ProjectConfig renamed = alpha;
	renamed.m_label = QStringLiteral("Alpha renamed");
	renamed.m_prompt = QStringLiteral("new prompt");
	const auto updatedDuringSession = fixture.m_controller->updateProject(renamed);
	QVERIFY2(updatedDuringSession.m_accepted, qPrintable(updatedDuringSession.m_error));
	QCOMPARE(active->m_label, QStringLiteral("Alpha 游戏"));
	QCOMPARE(active->m_projectPrompt, QStringLiteral("alpha prompt"));
	fixture.m_controller->setProjectDialogOpen(true);
	const auto blockedStart = fixture.m_controller->execute(fixture.start(QStringLiteral("alpha")));
	QCOMPARE(blockedStart.m_statusCode, 409);
	QVERIFY(blockedStart.m_error.contains(QStringLiteral("dialog")));
	fixture.m_controller->setProjectDialogOpen(false);

	QVERIFY(fixture.m_controller->execute(fixture.end(QStringLiteral("alpha"))).m_accepted);
	const auto updated = fixture.m_controller->updateProject(renamed);
	QVERIFY2(updated.m_accepted, qPrintable(updated.m_error));
	const auto* completed = fixture.m_store.session(QStringLiteral("alpha/2026-12-28-001"));
	QVERIFY(completed);
	QCOMPARE(completed->m_label, QStringLiteral("Alpha 游戏"));
	QCOMPARE(completed->m_projectPrompt, QStringLiteral("alpha prompt"));
	QVERIFY(QFileInfo::exists(QDir(sessionDirectory).filePath(QStringLiteral("session.json"))));

	const auto removed = fixture.m_controller->removeProject(QStringLiteral("alpha"));
	QVERIFY2(removed.m_accepted, qPrintable(removed.m_error));
	QVERIFY(!fixture.m_projectsStore.project(QStringLiteral("alpha")).has_value());
	QVERIFY(fixture.m_projectsStore.retiredProjectIds().contains(QStringLiteral("alpha")));
	QVERIFY(!fixture.m_projectsStore.boundary(QStringLiteral("alpha")).has_value());
	QVERIFY(QFileInfo::exists(QDir(sessionDirectory).filePath(QStringLiteral("session.json"))));
	const auto retiredReuse = fixture.m_controller->createProject(alpha);
	QCOMPARE(retiredReuse.m_statusCode, 409);
	QVERIFY(retiredReuse.m_error.contains(QStringLiteral("retired")));

	deck::ProjectConfig beta;
	beta.m_id = QStringLiteral("beta");
	beta.m_label = QStringLiteral("Beta");
	QVERIFY(fixture.m_controller->createProject(beta).m_accepted);
	const QString configPath = fixture.m_projectsStore.configPath();
	deck::ProjectStore reloaded;
	QVERIFY2(reloaded.load(configPath, &error), qPrintable(error));
	QVERIFY(reloaded.project(QStringLiteral("beta")).has_value());
	QVERIFY(!reloaded.project(QStringLiteral("alpha")).has_value());
	QVERIFY(reloaded.retiredProjectIds().contains(QStringLiteral("alpha")));
	const auto history = deck::SessionReader::readAll(reloaded.outputDirectory());
	bool foundAlpha = false;
	for (const auto& entry : history)
	{
		if (entry.m_state.key() == QStringLiteral("alpha/2026-12-28-001"))
		{
			foundAlpha = true;
		}
	}
	QVERIFY(foundAlpha);

	QVERIFY(fixture.m_controller->removeProject(QStringLiteral("beta")).m_accepted);
	deck::ProjectStore emptyReloaded;
	QVERIFY2(emptyReloaded.load(configPath, &error), qPrintable(error));
	QVERIFY(emptyReloaded.projects().isEmpty());
	QVERIFY(emptyReloaded.retiredProjectIds().contains(QStringLiteral("alpha")));
	QVERIFY(emptyReloaded.retiredProjectIds().contains(QStringLiteral("beta")));
	QVERIFY(QFileInfo::exists(QDir(sessionDirectory).filePath(QStringLiteral("session.json"))));
	const auto staleStart = fixture.m_controller->execute(fixture.start(QStringLiteral("alpha")));
	QCOMPARE(staleStart.m_statusCode, 400);
	QCOMPARE(staleStart.m_error, QStringLiteral("Unknown project"));
}

void SessionTest::projectValidationBoundariesAndUnknownSettings()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QDir root(temporary.path());
	QFile configFile(root.filePath(QStringLiteral("config.json")));
	QVERIFY(configFile.open(QIODevice::WriteOnly));
	QJsonObject config;
	config.insert(QStringLiteral("outputDir"), QStringLiteral("sessions"));
	QJsonObject projects;
	QJsonObject one = projectObject(QStringLiteral("One"));
	one.insert(QStringLiteral("customProjectFlag"), true);
	projects.insert(QStringLiteral("one"), one);
	deck::ProjectConfig oneConfig;
	oneConfig.m_id = QStringLiteral("one");
	oneConfig.m_label = QStringLiteral("One");
	QJsonObject two = projectObject(QStringLiteral("Two"));
	two.insert(QStringLiteral("customProjectFlag"), true);
	projects.insert(QStringLiteral("two"), two);
	config.insert(QStringLiteral("projects"), projects);
	QJsonObject recording;
	recording.insert(QStringLiteral("maxSeconds"), 600);
	recording.insert(QStringLiteral("customRecordingFlag"), QStringLiteral("keep"));
	config.insert(QStringLiteral("recording"), recording);
	QJsonObject whisper;
	whisper.insert(QStringLiteral("customWhisperFlag"), 7);
	config.insert(QStringLiteral("whisper"), whisper);
	config.insert(QStringLiteral("customSetting"), QJsonObject{{QStringLiteral("keep"), true}});
	QJsonObject boundaries;
	deck::CaptureBoundaryConfig oneBoundary;
	oneBoundary.m_sourceKind = QStringLiteral("window");
	oneBoundary.m_sourceHint = QStringLiteral("One Window");
	oneBoundary.m_pixelWidth = 640;
	oneBoundary.m_pixelHeight = 480;
	oneBoundary.m_rectangle = QRect(0, 0, 320, 240);
	deck::CaptureBoundaryConfig twoBoundary;
	twoBoundary.m_sourceKind = QStringLiteral("display");
	twoBoundary.m_sourceHint = QStringLiteral("Second Display");
	twoBoundary.m_pixelWidth = 1920;
	twoBoundary.m_pixelHeight = 1080;
	twoBoundary.m_rectangle = QRect(100, 100, 800, 600);
	boundaries.insert(QStringLiteral("one"), oneBoundary.toJson());
	boundaries.insert(QStringLiteral("two"), twoBoundary.toJson());
	config.insert(QStringLiteral("captureBoundaries"), boundaries);
	configFile.write(QJsonDocument(config).toJson());
	configFile.close();

	deck::ProjectStore store;
	QString error;
	QVERIFY2(store.load(configFile.fileName(), &error), qPrintable(error));
	QVERIFY(store.boundary(QStringLiteral("one")).has_value());
	QVERIFY(store.boundary(QStringLiteral("two")).has_value());

	deck::ProjectConfig reserved;
	reserved.m_id = QStringLiteral("con");
	reserved.m_label = QStringLiteral("Reserved");
	QVERIFY(!store.createProject(reserved, &error));
	QVERIFY(error.contains(QStringLiteral("reserved")));
	deck::ProjectConfig invalid;
	invalid.m_id = QStringLiteral("Upper");
	invalid.m_label = QStringLiteral("Invalid");
	QVERIFY(!store.createProject(invalid, &error));
	QVERIFY(!store.createProject(oneConfig, &error));
	QVERIFY(error.contains(QStringLiteral("exists")));

	deck::ProjectConfig unicode;
	unicode.m_id = QStringLiteral("unicode");
	unicode.m_label = QStringLiteral("游戏测试 🎮");
	QVERIFY2(store.createProject(unicode, &error), qPrintable(error));
	QCOMPARE(store.project(QStringLiteral("unicode"))->m_label, QStringLiteral("游戏测试 🎮"));
	QVERIFY(store.project(QStringLiteral("unicode"))->m_repo.isEmpty());

	QFile configRead(configFile.fileName());
	QVERIFY(configRead.open(QIODevice::ReadOnly));
	const QByteArray beforeFailure = configRead.readAll();
	configRead.close();
	store.setAtomicWriter(
		[](const QString&, const QByteArray&, QString* writerError)
		{
			if (writerError)
			{
				*writerError = QStringLiteral("Simulated config failure");
			}
			return false;
		}
	);
	deck::ProjectConfig four;
	four.m_id = QStringLiteral("four");
	four.m_label = QStringLiteral("Four");
	QVERIFY(!store.createProject(four, &error));
	QVERIFY(error.contains(QStringLiteral("Simulated config failure")));
	QVERIFY(!store.project(QStringLiteral("four")).has_value());
	deck::ProjectConfig renamedTwo;
	renamedTwo.m_id = QStringLiteral("two");
	renamedTwo.m_label = QStringLiteral("Renamed Two");
	QVERIFY(!store.updateProject(renamedTwo, true, &error));
	QVERIFY(store.project(QStringLiteral("two"))->m_label == QStringLiteral("Two"));
	QVERIFY(store.boundary(QStringLiteral("two")).has_value());
	QVERIFY(!store.removeProject(QStringLiteral("two"), &error));
	QVERIFY(store.project(QStringLiteral("two")).has_value());
	QVERIFY(!store.retiredProjectIds().contains(QStringLiteral("two")));
	QFile unchanged(configFile.fileName());
	QVERIFY(unchanged.open(QIODevice::ReadOnly));
	QCOMPARE(unchanged.readAll(), beforeFailure);
	unchanged.close();

	store.setAtomicWriter({});
	QVERIFY2(store.updateProject(renamedTwo, false, &error), qPrintable(error));
	QCOMPARE(store.project(QStringLiteral("two"))->m_label, QStringLiteral("Renamed Two"));
	QVERIFY(store.updateProject(oneConfig, false, &error));
	QVERIFY(store.boundary(QStringLiteral("one")).has_value());
	QVERIFY(store.boundary(QStringLiteral("two")).has_value());
	QVERIFY2(store.removeProject(QStringLiteral("one"), &error), qPrintable(error));
	QVERIFY(!store.boundary(QStringLiteral("one")).has_value());
	QVERIFY(store.boundary(QStringLiteral("two")).has_value());
	QVERIFY2(store.createProject(four, &error), qPrintable(error));

	deck::ProjectStore reloaded;
	QVERIFY2(reloaded.load(configFile.fileName(), &error), qPrintable(error));
	QVERIFY(reloaded.project(QStringLiteral("two")).has_value());
	QVERIFY(reloaded.project(QStringLiteral("two"))->m_label == QStringLiteral("Renamed Two"));
	QVERIFY(reloaded.project(QStringLiteral("unicode")).has_value());
	QVERIFY(reloaded.project(QStringLiteral("four")).has_value());
	QVERIFY(!reloaded.project(QStringLiteral("one")).has_value());
	QVERIFY(reloaded.boundary(QStringLiteral("two")).has_value());
	QCOMPARE(
		reloaded.boundary(QStringLiteral("two"))->m_sourceHint, QStringLiteral("Second Display")
	);
	QJsonObject reloadedRoot;
	QFile saved(configFile.fileName());
	QVERIFY(saved.open(QIODevice::ReadOnly));
	reloadedRoot = QJsonDocument::fromJson(saved.readAll()).object();
	QVERIFY(reloadedRoot.value(QStringLiteral("customSetting"))
				.toObject()
				.value(QStringLiteral("keep"))
				.toBool());
	QCOMPARE(
		reloadedRoot.value(QStringLiteral("recording"))
			.toObject()
			.value(QStringLiteral("customRecordingFlag"))
			.toString(),
		QStringLiteral("keep")
	);
	QCOMPARE(
		reloadedRoot.value(QStringLiteral("whisper"))
			.toObject()
			.value(QStringLiteral("customWhisperFlag"))
			.toInt(),
		7
	);
	QVERIFY(reloadedRoot.value(QStringLiteral("projects"))
				.toObject()
				.value(QStringLiteral("two"))
				.toObject()
				.value(QStringLiteral("customProjectFlag"))
				.toBool());
	QVERIFY(reloadedRoot.value(QStringLiteral("projects"))
				.toObject()
				.value(QStringLiteral("two"))
				.toObject()
				.contains(QStringLiteral("label")));
}

void SessionTest::retainedPromptUsedOnRetryAfterProjectEdit()
{
	Fixture fixture;
	deck::ProjectConfig demo;
	demo.m_id = QStringLiteral("demo");
	demo.m_label = QStringLiteral("Demo");
	demo.m_prompt = QStringLiteral("first prompt");
	QVERIFY(fixture.m_controller->updateProject(demo).m_accepted);
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	QVERIFY(fixture.m_controller->execute(fixture.toggle()).m_accepted);
	const QString recordingJob = fixture.m_activeRecordingJob;
	fixture.m_controller->completeRecording(recordingJob, true, QString());
	QCOMPARE(fixture.m_transcriptions.size(), 1);
	const QString firstTranscription = fixture.m_transcriptions.firstKey();
	QCOMPARE(fixture.m_transcriptions.first().m_prompt, QStringLiteral("first prompt"));
	fixture.m_controller->completeTranscription(
		firstTranscription, deck::TranscriptResult{}, QStringLiteral("simulated failure")
	);
	auto* session = fixture.m_store.session(QStringLiteral("demo/2026-12-28-001"));
	QVERIFY(session);
	QCOMPARE(session->m_observations.first().m_transcriptStatus, QStringLiteral("failed"));
	QVERIFY(fixture.m_controller->execute(fixture.end()).m_accepted);

	demo.m_label = QStringLiteral("Demo renamed");
	demo.m_prompt = QStringLiteral("second prompt");
	QVERIFY(fixture.m_controller->updateProject(demo).m_accepted);
	deck::Command retry;
	retry.m_requestId = QStringLiteral("retry-prompt");
	retry.m_type = deck::CommandType::RetryTranscription;
	retry.m_project = QStringLiteral("demo");
	retry.m_sessionId = QStringLiteral("2026-12-28-001");
	retry.m_observationId = QStringLiteral("001");
	const auto retried = fixture.m_controller->execute(retry);
	QVERIFY2(retried.m_accepted, qPrintable(retried.m_error));
	QCOMPARE(fixture.m_transcriptions.size(), 2);
	QCOMPARE(fixture.m_transcriptions.last().m_prompt, QStringLiteral("first prompt"));

	QJsonObject oldJson = session->toJson();
	oldJson.remove(QStringLiteral("projectPrompt"));
	const deck::SessionState legacy = deck::SessionState::fromJson(oldJson);
	QVERIFY(!legacy.m_hasProjectPrompt);
	QVERIFY(legacy.m_projectPrompt.isEmpty());
}

void SessionTest::controllerImportLegacyConfigurationIsExplicit()
{
	Fixture fixture(false, true);
	const QDir root(fixture.m_temporary.path());
	const QDir legacyDir(root.filePath(QStringLiteral("legacy config")));
	QVERIFY(QDir().mkpath(legacyDir.absolutePath()));
	const QDir legacySessions(legacyDir.filePath(QStringLiteral("legacy-sessions")));
	QVERIFY(QDir().mkpath(legacySessions.filePath(QStringLiteral("demo/2026-12-28-001"))));
	QJsonObject legacySession;
	legacySession.insert(QStringLiteral("schema"), 1);
	legacySession.insert(QStringLiteral("project"), QStringLiteral("demo"));
	legacySession.insert(QStringLiteral("id"), QStringLiteral("2026-12-28-001"));
	legacySession.insert(QStringLiteral("label"), QStringLiteral("Legacy Demo"));
	legacySession.insert(QStringLiteral("startedAt"), QStringLiteral("2026-12-28T00:00:00.000Z"));
	legacySession.insert(QStringLiteral("status"), QStringLiteral("complete"));
	QJsonArray observations;
	QJsonObject observation;
	observation.insert(QStringLiteral("id"), QStringLiteral("001"));
	observation.insert(QStringLiteral("kind"), QStringLiteral("note"));
	observation.insert(QStringLiteral("capturedAt"), QStringLiteral("2026-12-28T00:00:01.000Z"));
	observation.insert(QStringLiteral("transcript"), QStringLiteral("Legacy note"));
	observations.append(observation);
	legacySession.insert(QStringLiteral("observations"), observations);
	QFile sessionFile(legacySessions.filePath(QStringLiteral("demo/2026-12-28-001/session.json")));
	QVERIFY(sessionFile.open(QIODevice::WriteOnly));
	sessionFile.write(QJsonDocument(legacySession).toJson());
	sessionFile.close();

	QJsonObject project;
	project.insert(QStringLiteral("label"), QStringLiteral("Legacy Demo"));
	project.insert(QStringLiteral("repo"), QStringLiteral("../legacy repo"));
	QJsonObject projects;
	projects.insert(QStringLiteral("demo"), project);
	QJsonObject recording;
	recording.insert(QStringLiteral("maxSeconds"), 30);
	QJsonObject legacyConfig;
	legacyConfig.insert(QStringLiteral("outputDir"), QStringLiteral("legacy-sessions"));
	legacyConfig.insert(QStringLiteral("projects"), projects);
	legacyConfig.insert(QStringLiteral("recording"), recording);
	const QString legacyConfigPath = legacyDir.filePath(QStringLiteral("config.json"));
	QFile configFile(legacyConfigPath);
	QVERIFY(configFile.open(QIODevice::WriteOnly));
	configFile.write(QJsonDocument(legacyConfig).toJson());
	configFile.close();

	QSignalSpy projectsSpy(fixture.m_controller.get(), &deck::SessionController::projectsChanged);
	const auto imported = fixture.m_controller->importLegacyConfiguration(legacyConfigPath);
	QVERIFY2(imported.m_accepted, qPrintable(imported.m_error));
	QCOMPARE(projectsSpy.count(), 1);
	QVERIFY(fixture.m_projectsStore.project(QStringLiteral("demo")).has_value());
	QCOMPARE(
		fixture.m_projectsStore.project(QStringLiteral("demo"))->m_repo,
		QDir::cleanPath(legacyDir.absoluteFilePath(QStringLiteral("../legacy repo")))
	);
	QCOMPARE(
		fixture.m_projectsStore.legacyOutputDirectory(),
		QDir::cleanPath(legacySessions.absolutePath())
	);
	QVERIFY(
		fixture.m_projectsStore.outputDirectory() != fixture.m_projectsStore.legacyOutputDirectory()
	);
	const auto legacyHistory =
		deck::SessionReader::readAll(fixture.m_projectsStore.legacyOutputDirectory());
	QVERIFY(!legacyHistory.isEmpty());

	const auto started = fixture.m_controller->execute(fixture.start(QStringLiteral("demo")));
	QVERIFY(started.m_accepted);
	QVERIFY(!fixture.m_gitRequests.isEmpty());
	fixture.m_controller->completeGit(fixture.m_gitRequests.takeFirst(), deck::GitSnapshotResult{});
	const auto blocked = fixture.m_controller->importLegacyConfiguration(legacyConfigPath);
	QCOMPARE(blocked.m_statusCode, 409);
	QVERIFY(blocked.m_error.contains(QStringLiteral("active")));
	QVERIFY(fixture.m_controller->execute(fixture.end(QStringLiteral("demo"))).m_accepted);
	const auto removed = fixture.m_controller->removeProject(QStringLiteral("demo"));
	QVERIFY2(removed.m_accepted, qPrintable(removed.m_error));
	const QString legacySessionPath =
		legacySessions.filePath(QStringLiteral("demo/2026-12-28-001/session.json"));
	QFile beforeFile(legacySessionPath);
	QVERIFY(beforeFile.open(QIODevice::ReadOnly));
	const QByteArray before = beforeFile.readAll();
	beforeFile.close();
	const auto remaining =
		deck::SessionReader::readAll(fixture.m_projectsStore.legacyOutputDirectory());
	QVERIFY(!remaining.isEmpty());
	QFile afterFile(legacySessionPath);
	QVERIFY(afterFile.open(QIODevice::ReadOnly));
	QCOMPARE(afterFile.readAll(), before);
}

void SessionTest::recoveryFinalizesInterruptedRecordingSession()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	QVERIFY(fixture.m_controller->execute(fixture.toggle()).m_accepted);
	const auto sessions = fixture.m_store.sessions();
	QCOMPARE(sessions.size(), 1);
	auto* session = fixture.m_store.session(sessions.firstKey());
	QVERIFY(session);
	QCOMPARE(session->m_observations.size(), 1);
	auto& observation = session->m_observations.first();
	observation.m_recordingStatus = QStringLiteral("interrupted");
	observation.m_recordingError = QStringLiteral("Service interrupted during recording");
	observation.m_transcriptStatus = QStringLiteral("none");
	for (auto& job : session->m_pendingJobs)
	{
		if (job.m_kind == deck::JobKind::Recording)
		{
			job.m_status = QStringLiteral("failed");
		}
	}
	session->m_status = deck::SessionStatus::Finalizing;
	session->m_endedAt = QStringLiteral("2026-12-30T09:20:00.000Z");
	fixture.m_controller->resumePendingWork();
	QCOMPARE(session->m_status, deck::SessionStatus::Complete);
}

void SessionTest::recordingSettingsUpdatePersistsDevice()
{
	Fixture fixture;
	deck::RecordingConfig recording = fixture.m_projectsStore.recording();
	recording.m_audioDeviceId = QStringLiteral("test-microphone-id");
	recording.m_maxSeconds = 120;
	QString error;
	QVERIFY2(fixture.m_projectsStore.updateRecording(recording, &error), qPrintable(error));
	QCOMPARE(
		fixture.m_projectsStore.recording().m_audioDeviceId, QStringLiteral("test-microphone-id")
	);
	QCOMPARE(fixture.m_projectsStore.recording().m_maxSeconds, 120);
	deck::ProjectStore reloaded;
	QVERIFY2(reloaded.load(fixture.m_projectsStore.configPath(), &error), qPrintable(error));
	QCOMPARE(reloaded.recording().m_audioDeviceId, QStringLiteral("test-microphone-id"));
	QCOMPARE(reloaded.recording().m_maxSeconds, 120);
	deck::RecordingConfig invalid = recording;
	invalid.m_maxSeconds = 0;
	QVERIFY(!reloaded.updateRecording(invalid, &error));
	QVERIFY(error.contains(QStringLiteral("between 1 and 3600")));
	QCOMPARE(reloaded.recording().m_maxSeconds, 120);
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

void SessionTest::projectConflictAllowsSettingsAfterOrphanedRestart()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QDir root(temporary.path());
	const QJsonObject projects{
		{QStringLiteral("ssrd"), projectObject(QStringLiteral("SSRD"))},
		{QStringLiteral("other"), projectObject(QStringLiteral("Other"))}
	};
	const QString configPath = writeConfig(root, projects);
	deck::ProjectStore projectsStore;
	QString error;
	QVERIFY2(projectsStore.load(configPath, &error), qPrintable(error));
	const QDir sessions(projectsStore.outputDirectory());
	const auto writeSession = [&](const QString& project, const QString& id, const QJsonObject& object)
	{
		const QDir directory(sessions.filePath(project + QLatin1Char('/') + id));
		QVERIFY(QDir().mkpath(directory.path()));
		QFile file(directory.filePath(QStringLiteral("session.json")));
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
		file.close();
	};
	const auto sessionObject = [](const QString& project, const QString& id, const QString& started,
								  const QJsonArray& jobs)
	{
		QJsonObject object;
		object.insert(QStringLiteral("schema"), 3);
		object.insert(QStringLiteral("project"), project);
		object.insert(QStringLiteral("id"), id);
		object.insert(QStringLiteral("label"), project == QStringLiteral("ssrd")
				? QStringLiteral("SSRD")
				: QStringLiteral("Other"));
		object.insert(QStringLiteral("startedAt"), started);
		object.insert(QStringLiteral("endedAt"), started);
		object.insert(QStringLiteral("completedAt"), started);
		object.insert(QStringLiteral("status"), QStringLiteral("complete"));
		object.insert(QStringLiteral("gitStatus"), QStringLiteral("pending"));
		object.insert(QStringLiteral("observations"), QJsonArray());
		object.insert(QStringLiteral("drafts"), QJsonArray());
		object.insert(QStringLiteral("pendingJobs"), jobs);
		object.insert(QStringLiteral("nextSequence"), 1);
		object.insert(QStringLiteral("nextObservationNumber"), 1);
		object.insert(QStringLiteral("nextMediaNumber"), 1);
		object.insert(QStringLiteral("nextJobNumber"), 2);
		object.insert(QStringLiteral("nextDraftNumber"), 1);
		return object;
	};
	const QJsonArray pendingGit{QJsonObject{
		{QStringLiteral("id"), QStringLiteral("job-0001")},
		{QStringLiteral("sequence"), 1},
		{QStringLiteral("kind"), QStringLiteral("git")},
		{QStringLiteral("status"), QStringLiteral("pending")}
	}};
	writeSession(
		QStringLiteral("ssrd"),
		QStringLiteral("2026-12-27-001"),
		sessionObject(
			QStringLiteral("ssrd"),
			QStringLiteral("2026-12-27-001"),
			QStringLiteral("2026-12-27T09:00:00.000Z"),
			pendingGit
		)
	);
	writeSession(
		QStringLiteral("ssrd"),
		QStringLiteral("2026-12-28-001"),
		sessionObject(
			QStringLiteral("ssrd"),
			QStringLiteral("2026-12-28-001"),
			QStringLiteral("2026-12-28T09:00:00.000Z"),
			QJsonArray()
		)
	);
	writeSession(
		QStringLiteral("other"),
		QStringLiteral("2026-12-27-001"),
		sessionObject(
			QStringLiteral("other"),
			QStringLiteral("2026-12-27-001"),
			QStringLiteral("2026-12-27T09:00:00.000Z"),
			pendingGit
		)
	);
	const QString oldPath = sessions.filePath(QStringLiteral("ssrd/2026-12-27-001/session.json"));
	QFile oldFile(oldPath);
	QVERIFY(oldFile.open(QIODevice::ReadOnly));
	const QByteArray oldBytes = oldFile.readAll();
	oldFile.close();

	deck::CaptureBoundaryConfig initial;
	initial.m_sourceKind = QStringLiteral("window");
	initial.m_sourceHint = QStringLiteral("Firefox");
	initial.m_pixelWidth = 800;
	initial.m_pixelHeight = 600;
	initial.m_scale = 1.0;
	initial.m_rectangle = QRect(0, 0, 800, 600);
	initial.m_fullWindow = true;
	projectsStore.setBoundary(QStringLiteral("ssrd"), initial);
	QVERIFY2(projectsStore.save(&error), qPrintable(error));

	deck::SessionStore store;
	QVERIFY2(store.setOutputDirectory(sessions.path(), &error), qPrintable(error));
	QVERIFY2(store.acquireWriterLock(&error), qPrintable(error));
	QVERIFY2(store.recover(QStringLiteral("2026-12-28T00:00:00.000Z"), &error), qPrintable(error));
	deck::SessionController controller(&projectsStore, &store);

	const QJsonObject status = controller.statusJson();
	QCOMPARE(status.value(QStringLiteral("pending")).toInt(), 0);
	QCOMPARE(
		status.value(QStringLiteral("latest")).toObject().value(QStringLiteral("pending")).toInt(),
		0
	);
	QVERIFY(!controller.projectConflict(
		QStringLiteral("ssrd"), deck::ProjectAction::EditMetadata
	).m_blocked);
	QVERIFY(!controller.projectConflict(
		QStringLiteral("ssrd"), deck::ProjectAction::SetBoundary
	).m_blocked);
	QVERIFY(!controller.projectConflict(
		QStringLiteral("ssrd"), deck::ProjectAction::ClearBoundary
	).m_blocked);
	const deck::ProjectConflict removeConflict =
		controller.projectConflict(QStringLiteral("ssrd"), deck::ProjectAction::RemoveProject);
	QVERIFY(removeConflict.m_blocked);
	QCOMPARE(removeConflict.m_jobKind, QStringLiteral("git"));
	QCOMPARE(removeConflict.m_sessionId, QStringLiteral("2026-12-27-001"));
	QVERIFY(removeConflict.m_orphaned);
	QVERIFY(removeConflict.m_reason.contains(QStringLiteral("Git details")));
	const deck::ProjectConflict otherConflict =
		controller.projectConflict(QStringLiteral("other"), deck::ProjectAction::RemoveProject);
	QVERIFY(otherConflict.m_blocked);
	QVERIFY(otherConflict.m_orphaned);
	QCOMPARE(otherConflict.m_jobKind, QStringLiteral("git"));
	QVERIFY(!controller.projectConflict(
		QStringLiteral("ssrd"), deck::ProjectAction::ClearBoundary
	).m_blocked);

	deck::ProjectConfig renamed = *projectsStore.project(QStringLiteral("ssrd"));
	renamed.m_label = QStringLiteral("SSRD renamed");
	const auto updated = controller.updateProject(renamed);
	QVERIFY2(updated.m_accepted, qPrintable(updated.m_error));
	QCOMPARE(
		projectsStore.project(QStringLiteral("ssrd"))->m_label, QStringLiteral("SSRD renamed")
	);
	deck::CaptureBoundaryConfig replacement = initial;
	replacement.m_sourceHint = QStringLiteral("Replacement");
	QVERIFY2(
		controller.setProjectBoundary(QStringLiteral("ssrd"), replacement, std::nullopt, &error),
		qPrintable(error)
	);
	QVERIFY(projectsStore.boundary(QStringLiteral("ssrd")).has_value());
	QCOMPARE(
		projectsStore.boundary(QStringLiteral("ssrd"))->m_sourceHint,
		QStringLiteral("Replacement")
	);
	QVERIFY2(
		controller.clearProjectBoundary(QStringLiteral("ssrd"), &error), qPrintable(error)
	);
	QVERIFY(!projectsStore.boundary(QStringLiteral("ssrd")).has_value());
	const auto removed = controller.removeProject(QStringLiteral("ssrd"));
	QCOMPARE(removed.m_statusCode, 409);
	QVERIFY(QFileInfo::exists(oldPath));
	QFile after(oldPath);
	QVERIFY(after.open(QIODevice::ReadOnly));
	QCOMPARE(after.readAll(), oldBytes);

	const QJsonArray activity = controller.projectActivity();
	bool foundOrphaned = false;
	for (const QJsonValue& value : activity)
	{
		const QJsonObject record = value.toObject();
		if (record.value(QStringLiteral("project")).toString() == QStringLiteral("ssrd") &&
			record.value(QStringLiteral("jobId")).toString() == QStringLiteral("job-0001"))
		{
			foundOrphaned = true;
			QCOMPARE(record.value(QStringLiteral("state")).toString(), QStringLiteral("orphaned"));
			QVERIFY(record.value(QStringLiteral("orphaned")).toBool());
		}
	}
	QVERIFY(foundOrphaned);
}

void SessionTest::projectConflictKeepsLiveGitAndRecoveryProtected()
{
	Fixture fixture(true);
	const auto project = fixture.m_projectsStore.project(QStringLiteral("repo"));
	QVERIFY(project.has_value());
	const QString originalRepo = project->m_repo;
	const QString originalPrompt = project->m_prompt;
	QVERIFY(fixture.m_controller->execute(fixture.start(QStringLiteral("repo"))).m_accepted);
	QVERIFY(!fixture.m_gitRequests.isEmpty());
	const QString gitJobId = fixture.m_gitRequests.takeFirst();
	const auto* active = fixture.m_controller->activeSession();
	QVERIFY(active);
	QVERIFY(active->m_hasProjectPrompt);
	QVERIFY(active->m_hasProjectRepo);
	QCOMPARE(active->m_projectPrompt, originalPrompt);
	QCOMPARE(active->m_projectRepo, originalRepo);

	deck::ProjectConfig updated = *project;
	updated.m_label = QStringLiteral("Repo edited");
	updated.m_prompt = QStringLiteral("Updated prompt");
	updated.m_repo = QStringLiteral("another-repo");
	const auto updatedResult = fixture.m_controller->updateProject(updated);
	QVERIFY2(updatedResult.m_accepted, qPrintable(updatedResult.m_error));
	QCOMPARE(active->m_projectPrompt, originalPrompt);
	QCOMPARE(active->m_projectRepo, originalRepo);
	QCOMPARE(
		fixture.m_projectsStore.project(QStringLiteral("repo"))->m_repo,
		QStringLiteral("another-repo")
	);
	QVERIFY(!fixture.m_controller->projectConflict(
		QStringLiteral("demo"), deck::ProjectAction::EditMetadata
	).m_blocked);
	QVERIFY(!fixture.m_controller->projectConflict(
		QStringLiteral("demo"), deck::ProjectAction::RemoveProject
	).m_blocked);

	QVERIFY(fixture.m_controller->execute(fixture.end(QStringLiteral("repo"))).m_accepted);
	const auto* completed = fixture.m_store.session(QStringLiteral("repo/2026-12-28-001"));
	QVERIFY(completed);
	QCOMPARE(completed->m_status, deck::SessionStatus::Complete);
	const deck::ProjectConflict conflict =
		fixture.m_controller->projectConflict(
			QStringLiteral("repo"), deck::ProjectAction::RemoveProject
		);
	QVERIFY(conflict.m_blocked);
	QCOMPARE(conflict.m_jobKind, QStringLiteral("git"));
	QVERIFY(!conflict.m_orphaned);
	QVERIFY(conflict.m_reason.contains(QStringLiteral("Git details")));
	bool foundLive = false;
	for (const QJsonValue& value : fixture.m_controller->projectActivity())
	{
		const QJsonObject record = value.toObject();
		if (record.value(QStringLiteral("project")).toString() == QStringLiteral("repo") &&
			record.value(QStringLiteral("jobId")).toString() == gitJobId)
		{
			foundLive = true;
			QCOMPARE(record.value(QStringLiteral("state")).toString(), QStringLiteral("live"));
		}
	}
	QVERIFY(foundLive);

	fixture.m_controller->completeGit(gitJobId, deck::GitSnapshotResult{});
	QCOMPARE(completed->m_gitStatus, QStringLiteral("unavailable"));
	QCOMPARE(completed->m_pendingJobs.first().m_status, QStringLiteral("failed"));
	const auto removed = fixture.m_controller->removeProject(QStringLiteral("repo"));
	QVERIFY2(removed.m_accepted, qPrintable(removed.m_error));
}

void SessionTest::projectConflictKeepsTranscriptionAndDraftProtected()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	QVERIFY(fixture.m_controller->execute(fixture.toggle()).m_accepted);
	QVERIFY(!fixture.m_activeRecordingJob.isEmpty());
	fixture.m_controller->completeRecording(fixture.m_activeRecordingJob, true, {});
	QVERIFY(!fixture.m_transcriptions.isEmpty());
	QVERIFY(fixture.m_controller->execute(fixture.end()).m_accepted);
	const deck::ProjectConflict transcriptionConflict =
		fixture.m_controller->projectConflict(
			QStringLiteral("demo"), deck::ProjectAction::RemoveProject
		);
	QVERIFY(transcriptionConflict.m_blocked);
	QCOMPARE(transcriptionConflict.m_jobKind, QStringLiteral("transcription"));
	QVERIFY(!transcriptionConflict.m_orphaned);
	QVERIFY(transcriptionConflict.m_reason.contains(QStringLiteral("transcription")));

	Fixture draftFixture;
	QVERIFY(draftFixture.m_controller->execute(draftFixture.start()).m_accepted);
	QVERIFY(
		draftFixture.m_controller->execute(
			draftFixture.command(deck::CommandType::ReportBug, QStringLiteral("demo"))
		)
			.m_accepted
	);
	QVERIFY(draftFixture.m_controller->execute(draftFixture.end()).m_accepted);
	const deck::ProjectConflict draftConflict =
		draftFixture.m_controller->projectConflict(
			QStringLiteral("demo"), deck::ProjectAction::RemoveProject
		);
	QVERIFY(draftConflict.m_blocked);
	QCOMPARE(draftConflict.m_jobKind, QStringLiteral("draft"));
	QVERIFY(draftConflict.m_reason.contains(QStringLiteral("bug draft")));
	QVERIFY(!draftConflict.m_orphaned);
}

void SessionTest::captureAreaSelectionBlocksCaptureCommands()
{
	Fixture fixture;
	QVERIFY(fixture.m_controller->execute(fixture.start()).m_accepted);
	QVERIFY(fixture.m_controller->execute(fixture.toggle()).m_accepted);
	QVERIFY(!fixture.m_activeRecordingJob.isEmpty());
	fixture.m_controller->setCaptureAreaSelectionActive(true, QStringLiteral("demo"));
	const auto photo = fixture.m_controller->execute(fixture.capture());
	QCOMPARE(photo.m_statusCode, 409);
	QVERIFY(photo.m_error.contains(QStringLiteral("capture area")));
	const auto bug = fixture.m_controller->execute(
		fixture.command(deck::CommandType::ReportBug, QStringLiteral("demo"))
	);
	QCOMPARE(bug.m_statusCode, 409);
	QVERIFY(bug.m_error.contains(QStringLiteral("capture area")));
	const auto stop = fixture.m_controller->execute(fixture.toggle());
	QVERIFY2(stop.m_accepted, qPrintable(stop.m_error));
	QVERIFY(!fixture.m_stops.isEmpty());
	fixture.m_controller->setCaptureAreaSelectionActive(false);
	const auto snapshot = fixture.m_controller->execute(fixture.capture());
	QVERIFY2(snapshot.m_accepted, qPrintable(snapshot.m_error));

	QString error;
	deck::CaptureBoundaryConfig boundary;
	boundary.m_sourceKind = QStringLiteral("window");
	boundary.m_sourceHint = QStringLiteral("Target");
	boundary.m_pixelWidth = 640;
	boundary.m_pixelHeight = 360;
	boundary.m_scale = 1.0;
	boundary.m_rectangle = QRect(0, 0, 640, 360);
	boundary.m_fullWindow = true;
	const quint64 generation = fixture.m_controller->projectBoundaryGeneration(QStringLiteral("demo"));
	QVERIFY2(
		fixture.m_controller->setProjectBoundary(
			QStringLiteral("demo"), boundary, std::nullopt, &error
		),
		qPrintable(error)
	);
	QVERIFY(!fixture.m_controller->setProjectBoundary(
		QStringLiteral("demo"), boundary, generation, &error
	));
	QVERIFY(error.contains(QStringLiteral("changed")));
}

QTEST_MAIN(SessionTest)
