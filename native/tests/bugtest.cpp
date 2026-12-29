#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>

#include "bugdialog.hpp"
#include "bugtest.hpp"
#include "projectstore.hpp"
#include "sessioncontroller.hpp"
#include "sessionstore.hpp"
#include "stroke.hpp"

namespace
{
	struct BugFixture
	{
		explicit BugFixture(bool extraDraftData = false)
		{
			Q_UNUSED(extraDraftData);
			QJsonObject project;
			project.insert(QStringLiteral("label"), QStringLiteral("Demo"));
			QJsonObject projects;
			projects.insert(QStringLiteral("demo"), project);
			QJsonObject recording;
			recording.insert(QStringLiteral("maxSeconds"), 30);
			QJsonObject config;
			config.insert(QStringLiteral("outputDir"), QStringLiteral("sessions"));
			config.insert(QStringLiteral("projects"), projects);
			config.insert(QStringLiteral("recording"), recording);
			const QString configPath =
				QDir(m_temporary.path()).filePath(QStringLiteral("config.json"));
			QFile file(configPath);
			file.open(QIODevice::WriteOnly);
			file.write(QJsonDocument(config).toJson());
			file.close();
			QString error;
			m_valid = m_projectsStore.load(configPath, &error);
			QVERIFY2(m_valid, qPrintable(error));
			QVERIFY2(
				m_store.setOutputDirectory(m_projectsStore.outputDirectory(), &error),
				qPrintable(error)
			);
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
					m_captures.append(request);
					m_events.append(QStringLiteral("capture"));
				}
			);
			QObject::connect(
				m_controller.get(),
				&deck::SessionController::recordingStartRequested,
				[this](const deck::RecordingStartRequest& request)
				{
					m_recordingStarts.append(request);
				}
			);
			QObject::connect(
				m_controller.get(),
				&deck::SessionController::recordingStopRequested,
				[this](const deck::RecordingStopRequest& request)
				{
					m_recordingStops.append(request);
				}
			);
			QObject::connect(
				m_controller.get(),
				&deck::SessionController::transcriptionRequested,
				[this](const deck::TranscriptionRequest& request)
				{
					m_transcriptions.append(request);
				}
			);
			QObject::connect(
				m_controller.get(),
				&deck::SessionController::draftDialogRequested,
				[this](const QString&, const QString& draftId)
				{
					m_dialogs.append(draftId);
					m_events.append(QStringLiteral("dialog"));
				}
			);
			QObject::connect(
				m_controller.get(),
				&deck::SessionController::draftClosed,
				[this](const QString&, const QString& draftId)
				{
					m_closedDrafts.append(draftId);
				}
			);
			QObject::connect(
				m_controller.get(),
				&deck::SessionController::notification,
				[this](const QString& text, const QString&)
				{
					m_notifications.append(text);
					m_events.append(QStringLiteral("notify:") + text);
				}
			);
		}

		deck::Command
		command(deck::CommandType type, const QString& project = QStringLiteral("demo"))
		{
			deck::Command value;
			value.m_requestId = QStringLiteral("req-%1").arg(++m_requestCounter);
			value.m_type = type;
			value.m_project = project;
			return value;
		}

		void completeGitFor(const QString& revision = QStringLiteral("abc123"))
		{
			for (const auto& session : m_store.sessions())
			{
				for (const auto& job : session.m_pendingJobs)
				{
					if (job.m_kind == deck::JobKind::Git &&
						(job.m_status == QStringLiteral("pending") ||
						 job.m_status == QStringLiteral("running")))
					{
						deck::GitSnapshotResult result;
						deck::GitSnapshot snapshot;
						snapshot.m_revision = revision;
						snapshot.m_dirty = true;
						result.m_snapshot = snapshot;
						m_controller->completeGit(job.m_id, result);
					}
				}
			}
		}

		QString openBug()
		{
			auto start = command(deck::CommandType::StartSession);
			const auto started = m_controller->execute(start);
			Q_UNUSED(started);
			const auto bug = m_controller->execute(command(deck::CommandType::ReportBug));
			return bug.m_payload.value(QStringLiteral("draftId")).toString();
		}

		QTemporaryDir m_temporary;
		deck::ProjectStore m_projectsStore;
		deck::SessionStore m_store;
		std::unique_ptr<deck::SessionController> m_controller;
		QList<deck::CaptureRequest> m_captures;
		QList<deck::RecordingStartRequest> m_recordingStarts;
		QList<deck::RecordingStopRequest> m_recordingStops;
		QList<deck::TranscriptionRequest> m_transcriptions;
		QStringList m_dialogs;
		QStringList m_closedDrafts;
		QStringList m_notifications;
		QStringList m_events;
		int m_requestCounter = 0;
		quint64 m_tick = 0;
		bool m_valid = false;
	};

	QImage tinyImage(QColor color = Qt::white)
	{
		QImage image(32, 24, QImage::Format_ARGB32_Premultiplied);
		image.fill(color);
		return image;
	}
} // namespace

void BugTest::capturePrecedesDialogAndFailureStillAllowsSave()
{
	BugFixture fixture;
	const QString draftId = fixture.openBug();
	QVERIFY(!draftId.isEmpty());
	QCOMPARE(fixture.m_captures.size(), 1);
	QCOMPARE(fixture.m_dialogs.size(), 0);
	QVERIFY(fixture.m_recordingStarts.isEmpty());
	QVERIFY(fixture.m_controller->activeSession()->draft(draftId));
	QVERIFY(
		fixture.m_controller->activeSession()->draft(draftId)->m_capture.m_status ==
		QStringLiteral("pending")
	);
	fixture.completeGitFor();
	const QString jobId = fixture.m_captures.first().m_jobId;
	fixture.m_controller->completeCapture(jobId, tinyImage(Qt::red), QString());
	QVERIFY(fixture.m_store.waitForWrites());
	QCOMPARE(fixture.m_dialogs.size(), 1);
	QCOMPARE(fixture.m_dialogs.first(), draftId);
	const auto* draft = fixture.m_controller->activeSession()->draft(draftId);
	QVERIFY(draft);
	QCOMPARE(draft->m_capture.m_status, QStringLiteral("saved"));
	QVERIFY(fixture.m_recordingStarts.isEmpty());

	fixture.openBug(); // same draft focused, no second frame request
	QCOMPARE(fixture.m_captures.size(), 1);
	QCOMPARE(fixture.m_dialogs.size(), 2);
	QCOMPARE(fixture.m_dialogs.last(), draftId);

	deck::Command save;
	save.m_type = deck::CommandType::SaveBug;
	save.m_draftId = draftId;
	QVERIFY(fixture.m_controller->execute(save).m_accepted);
	const auto* session = fixture.m_controller->activeSession();
	QVERIFY(session);
	QCOMPARE(session->m_drafts.size(), 0);
	QCOMPARE(session->m_observations.size(), 1);
	const auto& bug = session->m_observations.first();
	QCOMPARE(bug.m_kind, deck::ObservationKind::Bug);
	QVERIFY(bug.m_structuredBug);
	QCOMPARE(bug.m_screenshots.size(), 1);
	QCOMPARE(bug.m_screenshots.first().m_status, QStringLiteral("saved"));
	QVERIFY(QFileInfo::exists(
		fixture.m_store.absoluteMediaPath(*session, bug.m_screenshots.first().m_path)
	));

	BugFixture failureFixture;
	const QString failureDraft = failureFixture.openBug();
	QCOMPARE(failureFixture.m_captures.size(), 1);
	failureFixture.m_controller->completeCapture(
		failureFixture.m_captures.first().m_jobId,
		QImage(),
		QStringLiteral("Permission missing; original instant unavailable")
	);
	QCOMPARE(failureFixture.m_dialogs.size(), 1);
	auto* failedDraft = failureFixture.m_controller->activeSession()->draft(failureDraft);
	QVERIFY(failedDraft);
	QCOMPARE(failedDraft->m_capture.m_status, QStringLiteral("failed"));
	QVERIFY(failedDraft->m_capture.m_error.contains(QStringLiteral("original instant")));
	failureFixture.m_controller->updateDraftField(
		failureDraft, QStringLiteral("comments"), QStringLiteral("Typed comment without image")
	);
	deck::Command saveFailed;
	saveFailed.m_type = deck::CommandType::SaveBug;
	saveFailed.m_draftId = failureDraft;
	QVERIFY(failureFixture.m_controller->execute(saveFailed).m_accepted);
	auto* failureSession = failureFixture.m_controller->activeSession();
	QVERIFY(failureSession);
	QCOMPARE(failureSession->m_observations.size(), 1);
	QCOMPARE(
		failureSession->m_observations.first().m_comments,
		QStringLiteral("Typed comment without image")
	);
	QCOMPARE(
		failureSession->m_observations.first().m_screenshots.first().m_status,
		QStringLiteral("failed")
	);
	QVERIFY(failureSession->m_observations.first().m_screenshots.first().m_error.contains(
		QStringLiteral("original instant")
	));
}

void BugTest::repeatedBugFocusesDraftAndBlocksOtherCapture()
{
	BugFixture fixture;
	const QString draftId = fixture.openBug();
	QCOMPARE(fixture.m_dialogs.size(), 0);
	auto repeat = fixture.command(deck::CommandType::ReportBug);
	const auto repeated = fixture.m_controller->execute(repeat);
	QVERIFY(repeated.m_accepted);
	QCOMPARE(repeated.m_payload.value(QStringLiteral("draftId")).toString(), draftId);
	QVERIFY(repeated.m_payload.value(QStringLiteral("existing")).toBool());
	QCOMPARE(fixture.m_captures.size(), 1);
	QCOMPARE(fixture.m_dialogs.size(), 1);
	QCOMPARE(fixture.m_controller->activeSession()->m_drafts.size(), 1);

	auto capture = fixture.command(deck::CommandType::CaptureScreenshot);
	capture.m_kind = deck::ObservationKind::Screenshot;
	QCOMPARE(fixture.m_controller->execute(capture).m_statusCode, 409);
	auto note = fixture.command(deck::CommandType::ToggleNote);
	note.m_kind = deck::ObservationKind::Observation;
	QCOMPARE(fixture.m_controller->execute(note).m_statusCode, 409);
	QVERIFY(fixture.m_recordingStarts.isEmpty());

	fixture.m_controller->completeCapture(
		fixture.m_captures.first().m_jobId, tinyImage(), QString()
	);
	QVERIFY(fixture.m_store.waitForWrites());
	QCOMPARE(fixture.m_dialogs.size(), 2);
	fixture.m_controller->updateDraftField(
		draftId, QStringLiteral("comments"), QStringLiteral("Ended by End")
	);
	QVERIFY(fixture.m_controller->execute(fixture.command(deck::CommandType::EndSession)).m_accepted
	);
	auto* session = fixture.m_store.latestSession();
	QVERIFY(session);
	QCOMPARE(session->m_drafts.size(), 0);
	QCOMPARE(session->m_observations.size(), 1);
	QCOMPARE(session->m_observations.first().m_kind, deck::ObservationKind::Bug);
	QCOMPARE(session->m_observations.first().m_comments, QStringLiteral("Ended by End"));
	QCOMPARE(session->m_status, deck::SessionStatus::Complete);
}

void BugTest::suspendsNoteAndResumesAsNewSegment()
{
	BugFixture fixture;
	QVERIFY(
		fixture.m_controller->execute(fixture.command(deck::CommandType::StartSession)).m_accepted
	);
	auto toggle = fixture.command(deck::CommandType::ToggleNote);
	toggle.m_kind = deck::ObservationKind::Observation;
	QVERIFY(fixture.m_controller->execute(toggle).m_accepted);
	QCOMPARE(fixture.m_recordingStarts.size(), 1);
	const QString noteJob = fixture.m_recordingStarts.first().m_jobId;

	const int eventsBeforeBug = fixture.m_events.size();
	const auto bugResult =
		fixture.m_controller->execute(fixture.command(deck::CommandType::ReportBug));
	const QString draftId = bugResult.m_payload.value(QStringLiteral("draftId")).toString();
	QCOMPARE(fixture.m_captures.size(), 1);
	QVERIFY(fixture.m_events.size() > eventsBeforeBug);
	QCOMPARE(fixture.m_events.at(eventsBeforeBug), QStringLiteral("capture"));
	for (int index = eventsBeforeBug + 1; index < fixture.m_events.size(); ++index)
	{
		const QString event = fixture.m_events.at(index);
		if (event.startsWith(QStringLiteral("notify:")) || event == QStringLiteral("dialog"))
		{
			QVERIFY(eventsBeforeBug < index);
		}
	}
	QCOMPARE(fixture.m_recordingStops.size(), 1);
	QCOMPARE(fixture.m_recordingStops.first().m_jobId, noteJob);
	auto* draft = fixture.m_controller->activeSession()->draft(draftId);
	QVERIFY(draft);
	QCOMPARE(draft->m_suspendedObservationId, QStringLiteral("001"));
	QVERIFY(draft->m_resumeAfterClosing);
	fixture.m_controller->completeRecording(noteJob, true, QString());
	QCOMPARE(fixture.m_transcriptions.size(), 1);
	deck::TranscriptResult firstText;
	firstText.m_text = QStringLiteral("first part");
	fixture.m_controller->completeTranscription(
		fixture.m_transcriptions.first().m_jobId, firstText, QString()
	);
	QVERIFY(
		fixture.m_controller->activeSession()->observation(QStringLiteral("001"))->m_takes.isEmpty()
	);
	fixture.m_controller->completeCapture(
		fixture.m_captures.first().m_jobId, tinyImage(Qt::blue), QString()
	);
	QVERIFY(fixture.m_store.waitForWrites());
	const int startsBeforeSave = fixture.m_recordingStarts.size();
	deck::Command save;
	save.m_type = deck::CommandType::SaveBug;
	save.m_draftId = draftId;
	QVERIFY(fixture.m_controller->execute(save).m_accepted);
	QCOMPARE(fixture.m_recordingStarts.size(), startsBeforeSave + 1);
	const auto& resumed = fixture.m_recordingStarts.last();
	QCOMPARE(resumed.m_observationId, QStringLiteral("001"));
	QCOMPARE(resumed.m_jobId == noteJob, false);
	auto* session = fixture.m_controller->activeSession();
	QVERIFY(session);
	QCOMPARE(session->m_observations.size(), 2);
	auto* note = session->observation(QStringLiteral("001"));
	QVERIFY(note);
	QCOMPARE(note->m_takes.size(), 0);
	QCOMPARE(note->m_audioSegments.size(), 2);
	QCOMPARE(note->m_audioSegments.at(1).m_path, QStringLiteral("audio/001-002.wav"));
	QVERIFY(note->m_structuredBug == false);
	const auto& bug = session->m_observations.at(1);
	QCOMPARE(bug.m_kind, deck::ObservationKind::Bug);
	QVERIFY(bug.m_structuredBug);
	QCOMPARE(bug.m_takes.size(), 0);
	fixture.m_controller->completeRecording(resumed.m_jobId, true, QString());
	QCOMPARE(fixture.m_transcriptions.size(), 2);
	deck::TranscriptResult secondText;
	secondText.m_text = QStringLiteral("second part");
	fixture.m_controller->completeTranscription(
		fixture.m_transcriptions.last().m_jobId, secondText, QString()
	);
	QCOMPARE(note->m_transcript, QStringLiteral("first part\nsecond part"));
	QVERIFY(fixture.m_controller->execute(fixture.command(deck::CommandType::EndSession)).m_accepted
	);
	QCOMPARE(session->m_status, deck::SessionStatus::Complete);
}

void BugTest::deviceLossOrEndPreventsResume()
{
	{
		BugFixture fixture;
		QVERIFY(fixture.m_controller->execute(fixture.command(deck::CommandType::StartSession))
					.m_accepted);
		auto toggle = fixture.command(deck::CommandType::ToggleNote);
		toggle.m_kind = deck::ObservationKind::Observation;
		QVERIFY(fixture.m_controller->execute(toggle).m_accepted);
		const QString noteJob = fixture.m_recordingStarts.first().m_jobId;
		const auto bug =
			fixture.m_controller->execute(fixture.command(deck::CommandType::ReportBug));
		const QString draftId = bug.m_payload.value(QStringLiteral("draftId")).toString();
		fixture.m_controller->completeRecording(noteJob, false, QStringLiteral("Microphone lost"));
		fixture.m_controller->completeCapture(
			fixture.m_captures.first().m_jobId, tinyImage(), QString()
		);
		QVERIFY(fixture.m_store.waitForWrites());
		const int startsBefore = fixture.m_recordingStarts.size();
		deck::Command save;
		save.m_type = deck::CommandType::SaveBug;
		save.m_draftId = draftId;
		QVERIFY(fixture.m_controller->execute(save).m_accepted);
		QCOMPARE(fixture.m_recordingStarts.size(), startsBefore);
		QVERIFY(
			fixture.m_controller->execute(fixture.command(deck::CommandType::EndSession)).m_accepted
		);
		QCOMPARE(fixture.m_store.latestSession()->m_status, deck::SessionStatus::Complete);
	}
	{
		BugFixture fixture;
		QVERIFY(fixture.m_controller->execute(fixture.command(deck::CommandType::StartSession))
					.m_accepted);
		auto toggle = fixture.command(deck::CommandType::ToggleNote);
		toggle.m_kind = deck::ObservationKind::Observation;
		QVERIFY(fixture.m_controller->execute(toggle).m_accepted);
		const QString noteJob = fixture.m_recordingStarts.first().m_jobId;
		const auto bug =
			fixture.m_controller->execute(fixture.command(deck::CommandType::ReportBug));
		const QString draftId = bug.m_payload.value(QStringLiteral("draftId")).toString();
		fixture.m_controller->completeRecording(noteJob, true, QString());
		fixture.m_controller->completeTranscription(
			fixture.m_transcriptions.first().m_jobId,
			deck::TranscriptResult{QStringLiteral("note"), QStringLiteral("en"), {}},
			QString()
		);
		fixture.m_controller->completeCapture(
			fixture.m_captures.first().m_jobId, tinyImage(), QString()
		);
		QVERIFY(fixture.m_store.waitForWrites());
		const int startsBefore = fixture.m_recordingStarts.size();
		QVERIFY(
			fixture.m_controller->execute(fixture.command(deck::CommandType::EndSession)).m_accepted
		);
		QCOMPARE(fixture.m_recordingStarts.size(), startsBefore);
		QVERIFY(fixture.m_closedDrafts.contains(draftId));
		auto* session = fixture.m_store.latestSession();
		QVERIFY(session);
		QCOMPARE(session->m_status, deck::SessionStatus::Complete);
		QCOMPARE(session->m_drafts.size(), 0);
	}
}

void BugTest::dictationBindsFieldPreservesTypingAndRetries()
{
	BugFixture fixture;
	QVERIFY(
		fixture.m_controller->execute(fixture.command(deck::CommandType::StartSession)).m_accepted
	);
	const auto bug = fixture.m_controller->execute(fixture.command(deck::CommandType::ReportBug));
	const QString draftId = bug.m_payload.value(QStringLiteral("draftId")).toString();
	fixture.m_controller->completeCapture(
		fixture.m_captures.first().m_jobId, tinyImage(), QString()
	);
	QVERIFY(fixture.m_store.waitForWrites());
	QCOMPARE(fixture.m_dialogs.size(), 1);
	fixture.m_controller->updateDraftField(
		draftId, QStringLiteral("comments"), QStringLiteral("Hello ")
	);
	QVERIFY(fixture.m_recordingStarts.isEmpty());

	deck::Command dictate;
	dictate.m_type = deck::CommandType::DictateField;
	dictate.m_project = QStringLiteral("demo");
	dictate.m_draftId = draftId;
	dictate.m_fieldId = QStringLiteral("comments");
	dictate.m_insertionPosition = 6;
	const auto takeStart = fixture.m_controller->execute(dictate);
	QVERIFY(takeStart.m_accepted);
	const QString takeId = takeStart.m_payload.value(QStringLiteral("takeId")).toString();
	QCOMPARE(fixture.m_recordingStarts.size(), 1);
	QCOMPARE(fixture.m_recordingStarts.first().m_draftId, draftId);
	auto* draft = fixture.m_controller->activeSession()->draft(draftId);
	QVERIFY(draft);
	QCOMPARE(draft->m_takes.size(), 1);
	QCOMPARE(draft->m_takes.first().m_fieldId, QStringLiteral("comments"));
	QCOMPARE(draft->m_takes.first().m_insertionPosition, 6);
	QCOMPARE(draft->m_takes.first().m_fieldSnapshot, QStringLiteral("Hello "));

	// Second Dictate press stops the take; it does not disturb any normal observation.
	fixture.m_controller->updateDraftField(
		draftId, QStringLiteral("comments"), QStringLiteral("Hello world")
	);
	const auto stopTake = fixture.m_controller->execute(dictate);
	QVERIFY(stopTake.m_accepted);
	QCOMPARE(stopTake.m_payload.value(QStringLiteral("recording")).toBool(), false);
	QCOMPARE(fixture.m_recordingStops.size(), 1);
	QCOMPARE(fixture.m_recordingStops.first().m_takeId, takeId);
	QCOMPARE(draft->m_takes.size(), 1);

	fixture.m_controller->completeRecording(takeId, true, QString());
	QCOMPARE(fixture.m_transcriptions.size(), 1);
	deck::TranscriptResult transcript;
	transcript.m_text = QStringLiteral("dictated");
	fixture.m_controller->completeTranscription(
		fixture.m_transcriptions.first().m_jobId, transcript, QString()
	);
	draft = fixture.m_controller->activeSession()->draft(draftId);
	QVERIFY(draft);
	QCOMPARE(draft->m_comments, QStringLiteral("Hello world"));
	QCOMPARE(draft->m_takes.first().m_transcript, QStringLiteral("dictated"));
	QVERIFY(draft->m_takes.first().m_needsReview);
	QVERIFY(!draft->m_takes.first().m_inserted);
	QVERIFY(fixture.m_controller->reviewDraftTake(draftId, takeId, 11));
	QCOMPARE(
		fixture.m_controller->activeSession()->draft(draftId)->m_comments,
		QStringLiteral("Hello worlddictated")
	);
	QVERIFY(fixture.m_controller->activeSession()->draft(draftId)->m_takes.first().m_inserted);

	// Unambiguous second take inserts into its bound field even if another field changes.
	deck::Command second = dictate;
	second.m_insertionPosition = 0;
	const auto secondStart = fixture.m_controller->execute(second);
	QVERIFY(secondStart.m_accepted);
	const QString secondTake = secondStart.m_payload.value(QStringLiteral("takeId")).toString();
	fixture.m_controller->updateDraftField(
		draftId, QStringLiteral("title"), QStringLiteral("Typed title")
	);
	fixture.m_controller->completeRecording(secondTake, true, QString());
	QCOMPARE(fixture.m_transcriptions.size(), 2);
	deck::TranscriptResult secondResult;
	secondResult.m_text = QStringLiteral("Prefix ");
	fixture.m_controller->completeTranscription(
		fixture.m_transcriptions.last().m_jobId, secondResult, QString()
	);
	QCOMPARE(
		fixture.m_controller->activeSession()->draft(draftId)->m_comments,
		QStringLiteral("Prefix Hello worlddictated")
	);
	QCOMPARE(
		fixture.m_controller->activeSession()->draft(draftId)->m_title,
		QStringLiteral("Typed title")
	);

	// Failed take retains raw failure and retry inserts once.
	deck::Command third = dictate;
	third.m_insertionPosition = 0;
	const auto thirdStart = fixture.m_controller->execute(third);
	const QString thirdTake = thirdStart.m_payload.value(QStringLiteral("takeId")).toString();
	fixture.m_controller->completeRecording(thirdTake, true, QString());
	const QString failedTranscriptionJob = fixture.m_transcriptions.last().m_jobId;
	fixture.m_controller->completeTranscription(
		failedTranscriptionJob, deck::TranscriptResult{}, QStringLiteral("Model unavailable")
	);
	auto* failedDraft = fixture.m_controller->activeSession()->draft(draftId);
	QVERIFY(failedDraft);
	QCOMPARE(failedDraft->m_takes.last().m_status, QStringLiteral("failed"));
	QVERIFY(failedDraft->m_takes.last().m_audioAvailable);
	const QString beforeRetry = failedDraft->m_comments;
	fixture.m_controller->retryDraftTake(draftId, thirdTake);
	QCOMPARE(fixture.m_transcriptions.size(), 4);
	deck::TranscriptResult retried;
	retried.m_text = QStringLiteral("Retry ");
	fixture.m_controller->completeTranscription(
		fixture.m_transcriptions.last().m_jobId, retried, QString()
	);
	QCOMPARE(
		fixture.m_controller->activeSession()->draft(draftId)->m_comments,
		QStringLiteral("Retry ") + beforeRetry
	);
	QCOMPARE(
		fixture.m_controller->activeSession()->draft(draftId)->m_takes.last().m_status,
		QStringLiteral("saved")
	);
	QVERIFY(fixture.m_controller->activeSession()->draft(draftId)->m_takes.last().m_inserted);
}

void BugTest::saveWhileDictatingCommitsAfterPendingTake()
{
	BugFixture fixture;
	QVERIFY(
		fixture.m_controller->execute(fixture.command(deck::CommandType::StartSession)).m_accepted
	);
	const auto bug = fixture.m_controller->execute(fixture.command(deck::CommandType::ReportBug));
	const QString draftId = bug.m_payload.value(QStringLiteral("draftId")).toString();
	fixture.m_controller->completeCapture(
		fixture.m_captures.first().m_jobId, tinyImage(), QString()
	);
	QVERIFY(fixture.m_store.waitForWrites());
	fixture.m_controller->updateDraftField(
		draftId, QStringLiteral("comments"), QStringLiteral("Base ")
	);
	deck::Stroke stroke;
	stroke.m_points = {QPointF(4, 4), QPointF(12, 12)};
	fixture.m_controller->updateDraftStrokes(draftId, {stroke});
	deck::Command dictate;
	dictate.m_type = deck::CommandType::DictateField;
	dictate.m_project = QStringLiteral("demo");
	dictate.m_draftId = draftId;
	dictate.m_fieldId = QStringLiteral("comments");
	dictate.m_insertionPosition = 5;
	const auto take = fixture.m_controller->execute(dictate);
	QVERIFY(take.m_accepted);
	const QString takeId = take.m_payload.value(QStringLiteral("takeId")).toString();
	deck::Command save;
	save.m_type = deck::CommandType::SaveBug;
	save.m_draftId = draftId;
	const auto saved = fixture.m_controller->execute(save);
	QVERIFY(saved.m_accepted);
	QCOMPARE(saved.m_payload.value(QStringLiteral("status")).toString(), QStringLiteral("saving"));
	QVERIFY(fixture.m_closedDrafts.contains(draftId));
	QCOMPARE(fixture.m_recordingStops.size(), 1);
	QVERIFY(fixture.m_controller->activeSession()->draft(draftId) != nullptr);
	QCOMPARE(fixture.m_controller->activeSession()->m_observations.size(), 0);
	fixture.m_controller->completeRecording(takeId, true, QString());
	QCOMPARE(fixture.m_transcriptions.size(), 1);
	deck::TranscriptResult result;
	result.m_text = QStringLiteral("dictated");
	fixture.m_controller->completeTranscription(
		fixture.m_transcriptions.first().m_jobId, result, QString()
	);
	auto* session = fixture.m_controller->activeSession();
	QVERIFY(session);
	QCOMPARE(session->m_drafts.size(), 0);
	QCOMPARE(session->m_observations.size(), 1);
	const auto& observation = session->m_observations.first();
	QCOMPARE(observation.m_kind, deck::ObservationKind::Bug);
	QCOMPARE(observation.m_comments, QStringLiteral("Base dictated"));
	QCOMPARE(observation.m_takes.size(), 1);
	QCOMPARE(observation.m_takes.first().m_transcript, QStringLiteral("dictated"));
	QCOMPARE(observation.m_screenshots.size(), 1);
	QCOMPARE(observation.m_screenshots.first().m_status, QStringLiteral("saved"));
	QVERIFY(fixture.m_controller->execute(fixture.command(deck::CommandType::EndSession)).m_accepted
	);
	QCOMPARE(session->m_status, deck::SessionStatus::Complete);
}

void BugTest::saveDraftReopensIntactAndDiscardCleansMedia()
{
	BugFixture fixture;
	QVERIFY(
		fixture.m_controller->execute(fixture.command(deck::CommandType::StartSession)).m_accepted
	);
	const auto bug = fixture.m_controller->execute(fixture.command(deck::CommandType::ReportBug));
	const QString draftId = bug.m_payload.value(QStringLiteral("draftId")).toString();
	fixture.m_controller->completeCapture(
		fixture.m_captures.first().m_jobId, tinyImage(), QString()
	);
	QVERIFY(fixture.m_store.waitForWrites());
	fixture.m_controller->updateDraftField(
		draftId, QStringLiteral("title"), QStringLiteral("Saved title")
	);
	fixture.m_controller->updateDraftField(
		draftId, QStringLiteral("comments"), QStringLiteral("Saved comments")
	);
	deck::Stroke stroke;
	stroke.m_points = {QPointF(1, 1), QPointF(9, 9)};
	fixture.m_controller->updateDraftStrokes(draftId, {stroke});
	deck::Command dictate;
	dictate.m_type = deck::CommandType::DictateField;
	dictate.m_project = QStringLiteral("demo");
	dictate.m_draftId = draftId;
	dictate.m_fieldId = QStringLiteral("comments");
	dictate.m_insertionPosition = 0;
	const auto take = fixture.m_controller->execute(dictate);
	const QString takeId = take.m_payload.value(QStringLiteral("takeId")).toString();
	QFile takeAudio(fixture.m_store.absoluteMediaPath(
		*fixture.m_controller->activeSession(), fixture.m_recordingStarts.first().m_relativePath
	));
	QVERIFY(takeAudio.open(QIODevice::WriteOnly));
	takeAudio.write(QByteArray(128, 'w'));
	takeAudio.close();

	deck::Command saveDraft;
	saveDraft.m_type = deck::CommandType::SaveBugDraft;
	saveDraft.m_draftId = draftId;
	QVERIFY(fixture.m_controller->execute(saveDraft).m_accepted);
	QVERIFY(fixture.m_closedDrafts.contains(draftId));
	auto* draft = fixture.m_controller->activeSession()->draft(draftId);
	QVERIFY(draft);
	QCOMPARE(draft->m_title, QStringLiteral("Saved title"));
	QCOMPARE(draft->m_comments, QStringLiteral("Saved comments"));
	QCOMPARE(draft->m_capture.m_strokes.size(), 1);
	QCOMPARE(draft->m_takes.size(), 1);
	QCOMPARE(draft->m_takes.first().m_id, takeId);
	QCOMPARE(draft->m_takes.first().m_status, QStringLiteral("stopping"));

	const auto reopened =
		fixture.m_controller->execute(fixture.command(deck::CommandType::ReportBug));
	QVERIFY(reopened.m_payload.value(QStringLiteral("existing")).toBool());
	QCOMPARE(reopened.m_payload.value(QStringLiteral("draftId")).toString(), draftId);
	QCOMPARE(fixture.m_captures.size(), 1);
	QCOMPARE(fixture.m_dialogs.size(), 2);
	QCOMPARE(fixture.m_dialogs.last(), draftId);

	deck::Command discard;
	discard.m_type = deck::CommandType::DiscardBugDraft;
	discard.m_draftId = draftId;
	QVERIFY(fixture.m_controller->execute(discard).m_accepted);
	QVERIFY(fixture.m_controller->activeSession()->m_drafts.isEmpty());
	QVERIFY(fixture.m_controller->activeSession()->m_observations.isEmpty());
	const QString draftCapture = fixture.m_captures.first().m_relativePath;
	QVERIFY(!QFileInfo::exists(
		fixture.m_store.absoluteMediaPath(*fixture.m_controller->activeSession(), draftCapture)
	));
	QVERIFY(!QFileInfo::exists(fixture.m_store.absoluteMediaPath(
		*fixture.m_controller->activeSession(), fixture.m_recordingStarts.first().m_relativePath
	)));
	QVERIFY(fixture.m_controller->execute(fixture.command(deck::CommandType::EndSession)).m_accepted
	);
	QCOMPARE(fixture.m_store.latestSession()->m_status, deck::SessionStatus::Complete);
}

void BugTest::draftRecoveryRestoresTextStrokesAndPendingTakes()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	QString sessionKey;
	QString draftId;
	QString takeId;
	QString draftCapturePath;
	QString takeAudioPath;
	{
		QJsonObject project;
		project.insert(QStringLiteral("label"), QStringLiteral("Demo"));
		QJsonObject projects;
		projects.insert(QStringLiteral("demo"), project);
		QJsonObject recording;
		recording.insert(QStringLiteral("maxSeconds"), 30);
		QJsonObject config;
		config.insert(QStringLiteral("outputDir"), QStringLiteral("sessions"));
		config.insert(QStringLiteral("projects"), projects);
		config.insert(QStringLiteral("recording"), recording);
		const QString configPath = QDir(temporary.path()).filePath(QStringLiteral("config.json"));
		QFile configFile(configPath);
		configFile.open(QIODevice::WriteOnly);
		configFile.write(QJsonDocument(config).toJson());
		configFile.close();
		deck::ProjectStore projectsStore;
		QString error;
		QVERIFY2(projectsStore.load(configPath, &error), qPrintable(error));
		deck::SessionStore store;
		QVERIFY2(
			store.setOutputDirectory(projectsStore.outputDirectory(), &error), qPrintable(error)
		);
		QVERIFY2(store.acquireWriterLock(&error), qPrintable(error));
		QVERIFY2(
			store.recover(QStringLiteral("2026-12-28T00:00:00.000Z"), &error), qPrintable(error)
		);
		deck::SessionController controller(&projectsStore, &store);
		QList<deck::CaptureRequest> captures;
		QList<deck::RecordingStartRequest> starts;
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
		deck::Command start;
		start.m_type = deck::CommandType::StartSession;
		start.m_project = QStringLiteral("demo");
		QVERIFY(controller.execute(start).m_accepted);
		sessionKey = controller.activeSession()->key();
		deck::Command bug;
		bug.m_type = deck::CommandType::ReportBug;
		bug.m_project = QStringLiteral("demo");
		const auto bugResult = controller.execute(bug);
		draftId = bugResult.m_payload.value(QStringLiteral("draftId")).toString();
		controller.completeCapture(captures.first().m_jobId, tinyImage(Qt::green), QString());
		QVERIFY(store.waitForWrites());
		controller.updateDraftField(
			draftId, QStringLiteral("title"), QStringLiteral("Crash title")
		);
		controller.updateDraftField(
			draftId, QStringLiteral("comments"), QStringLiteral("Crash notes")
		);
		deck::Stroke stroke;
		stroke.m_points = {QPointF(2, 2), QPointF(8, 8)};
		controller.updateDraftStrokes(draftId, {stroke});
		deck::Command dictate;
		dictate.m_type = deck::CommandType::DictateField;
		dictate.m_project = QStringLiteral("demo");
		dictate.m_draftId = draftId;
		dictate.m_fieldId = QStringLiteral("comments");
		dictate.m_insertionPosition = 0;
		const auto take = controller.execute(dictate);
		takeId = take.m_payload.value(QStringLiteral("takeId")).toString();
		draftCapturePath = captures.first().m_relativePath;
		takeAudioPath = starts.first().m_relativePath;
		// Simulate a partial WAV file left by forced termination.
		{
			QFile audioFile(store.absoluteMediaPath(*store.session(sessionKey), takeAudioPath));
			QVERIFY(audioFile.open(QIODevice::WriteOnly));
			audioFile.write(QByteArray(128, 'w'));
		}
		store.releaseWriterLock();
	}
	deck::ProjectStore projectsStore;
	QString error;
	QVERIFY2(
		projectsStore.load(QDir(temporary.path()).filePath(QStringLiteral("config.json")), &error),
		qPrintable(error)
	);
	deck::SessionStore recovered;
	QVERIFY2(
		recovered.setOutputDirectory(projectsStore.outputDirectory(), &error), qPrintable(error)
	);
	QVERIFY2(recovered.acquireWriterLock(&error), qPrintable(error));
	QVERIFY2(
		recovered.recover(QStringLiteral("2026-12-28T02:00:00.000Z"), &error), qPrintable(error)
	);
	deck::SessionController controller(&projectsStore, &recovered);
	QList<deck::TranscriptionRequest> requests;
	QObject::connect(
		&controller,
		&deck::SessionController::transcriptionRequested,
		[&requests](const deck::TranscriptionRequest& request)
		{
			requests.append(request);
		}
	);
	controller.resumePendingWork();
	const auto* session = recovered.session(sessionKey);
	QVERIFY(session);
	QCOMPARE(session->m_drafts.size(), 0);
	QCOMPARE(session->m_observations.size(), 1);
	QCOMPARE(session->m_status, deck::SessionStatus::Complete);
	const auto& observation = session->m_observations.first();
	QCOMPARE(observation.m_kind, deck::ObservationKind::Bug);
	QCOMPARE(observation.m_title, QStringLiteral("Crash title"));
	QCOMPARE(observation.m_comments, QStringLiteral("Crash notes"));
	QCOMPARE(observation.m_screenshots.size(), 1);
	QCOMPARE(observation.m_screenshots.first().m_status, QStringLiteral("saved"));
	QCOMPARE(
		observation.m_screenshots.first().m_path, QStringLiteral("screenshots/001.marked.png")
	);
	QCOMPARE(
		observation.m_screenshots.first().m_originalPath,
		QStringLiteral("screenshots/001.original.png")
	);
	QCOMPARE(
		observation.m_screenshots.first().m_strokesPath,
		QStringLiteral("screenshots/001.strokes.json")
	);
	QCOMPARE(observation.m_takes.size(), 1);
	QCOMPARE(observation.m_takes.first().m_id, takeId);
	QCOMPARE(observation.m_takes.first().m_status, QStringLiteral("failed"));
	QVERIFY(observation.m_takes.first().m_audioAvailable);
	QVERIFY(QFileInfo::exists(
		recovered.absoluteMediaPath(*session, observation.m_takes.first().m_audioPath)
	));
	QVERIFY(!QFileInfo::exists(recovered.absoluteMediaPath(*session, draftCapturePath)));
	QVERIFY(requests.isEmpty());
}

void BugTest::bugDialogIsApplicationModalAndDoesNotStartMicrophone()
{
	BugFixture fixture;
	const QString draftId = fixture.openBug();
	fixture.m_controller->completeCapture(
		fixture.m_captures.first().m_jobId, tinyImage(), QString()
	);
	QVERIFY(fixture.m_store.waitForWrites());
	const QString sessionKey = fixture.m_controller->activeSession()->key();
	fixture.m_controller->updateDraftField(
		draftId, QStringLiteral("comments"), QStringLiteral("Typed in dialog")
	);
	const int startsBefore = fixture.m_recordingStarts.size();
	auto* dialog = new BugDialog(fixture.m_controller.get(), sessionKey, draftId);
	QCOMPARE(dialog->windowModality(), Qt::ApplicationModal);
	QCOMPARE(dialog->draftId(), draftId);
	dialog->show();
	QCoreApplication::processEvents();
	QCOMPARE(fixture.m_recordingStarts.size(), startsBefore);
	QPushButton* save = nullptr;
	for (QPushButton* button : dialog->findChildren<QPushButton*>())
	{
		if (button->text() == QStringLiteral("Save Bug"))
		{
			save = button;
			break;
		}
	}
	QVERIFY(save);
	save->click();
	QCoreApplication::processEvents();
	QVERIFY(fixture.m_controller->activeSession()->m_drafts.isEmpty());
	QCOMPARE(fixture.m_controller->activeSession()->m_observations.size(), 1);
	QCOMPARE(
		fixture.m_controller->activeSession()->m_observations.first().m_comments,
		QStringLiteral("Typed in dialog")
	);
	QCOMPARE(fixture.m_recordingStarts.size(), startsBefore);
}

QTEST_MAIN(BugTest)
