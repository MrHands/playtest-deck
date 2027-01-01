#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QPointer>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStringList>
#include <QVariant>

#include "sessioncontroller.hpp"
#include "strokerenderer.hpp"

namespace deck
{
	namespace
	{
		bool fileLargerThan(const QString& path, qint64 minimum)
		{
			const QFileInfo info(path);
			return info.exists() && info.size() > minimum;
		}

		bool saveBytesSync(const QString& path, const QByteArray& bytes, QString* error)
		{
			QDir().mkpath(QFileInfo(path).absolutePath());
			QSaveFile file(path);
			if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() ||
				!file.commit())
			{
				if (error)
				{
					*error = file.errorString();
				}
				return false;
			}
			return true;
		}

		bool saveImageSync(const QString& path, const QImage& image, QString* error)
		{
			QDir().mkpath(QFileInfo(path).absolutePath());
			QSaveFile file(path);
			if (!file.open(QIODevice::WriteOnly) || !image.save(&file, "PNG") || !file.commit())
			{
				if (error)
				{
					*error = file.errorString();
				}
				return false;
			}
			return true;
		}

		bool copyFileSync(const QString& source, const QString& destination, QString* error)
		{
			QFile input(source);
			if (!input.open(QIODevice::ReadOnly))
			{
				if (error)
				{
					*error = input.errorString();
				}
				return false;
			}
			return saveBytesSync(destination, input.readAll(), error);
		}

		QString editBaseStem(const QString& relativePath)
		{
			QString stem = relativePath;
			if (stem.endsWith(QStringLiteral(".png")))
			{
				stem.chop(4);
			}
			static const QRegularExpression s_marked(QStringLiteral("\\.marked(?:-\\d+)?$"));
			stem.remove(s_marked);
			return stem;
		}

		QString scopedJobId(const SessionState& session, const QString& jobId)
		{
			return jobId.contains(QLatin1Char('/')) ? jobId
													: session.key() + QLatin1Char('/') + jobId;
		}

		QString jobKindLabel(JobKind kind)
		{
			switch (kind)
			{
			case JobKind::Git:
				return QStringLiteral("Git details");
			case JobKind::Capture:
				return QStringLiteral("screenshot");
			case JobKind::Recording:
				return QStringLiteral("recording");
			case JobKind::Transcription:
				return QStringLiteral("transcription");
			case JobKind::DraftCapture:
				return QStringLiteral("bug screenshot");
			case JobKind::DraftRecording:
				return QStringLiteral("bug dictation");
			case JobKind::DraftTranscription:
				return QStringLiteral("bug transcription");
			}
			return QStringLiteral("job");
		}

		QString jobConflictMessage(const SessionState& session, const PendingJob& job)
		{
			const QString name = session.m_label.isEmpty() ? session.m_project : session.m_label;
			switch (job.m_kind)
			{
			case JobKind::Capture:
				if (!job.m_observationId.isEmpty())
				{
					return QStringLiteral("Finishing screenshot %1 for %2. Try again when it's "
										  "saved.")
						.arg(job.m_observationId, name);
				}
				return QStringLiteral("Finishing screenshot for %1. Try again when it's saved.")
					.arg(name);
			case JobKind::Git:
				return QStringLiteral("Finishing Git details for %1. Try again when it's saved.")
					.arg(name);
			case JobKind::Recording:
				return QStringLiteral("Saving the recording for %1. Try again when it's saved.")
					.arg(name);
			case JobKind::Transcription:
				return QStringLiteral("Finishing transcription for %1. Try again when it's saved.")
					.arg(name);
			case JobKind::DraftCapture:
				return QStringLiteral("Finishing bug screenshot for %1. Try again when it's "
									  "saved.")
					.arg(name);
			case JobKind::DraftRecording:
				return QStringLiteral("Finishing bug dictation for %1. Try again when it's "
									  "saved.")
					.arg(name);
			case JobKind::DraftTranscription:
				return QStringLiteral("Finishing bug transcription for %1. Try again when it's "
									  "saved.")
					.arg(name);
			}
			return QStringLiteral("Finishing work for %1. Try again when it's saved.").arg(name);
		}

		SessionState* findSessionContainingJob(
			SessionStore* store, const QString& jobId, PendingJob** jobOut = nullptr
		)
		{
			const qsizetype separator = jobId.lastIndexOf(QLatin1Char('/'));
			if (separator < 0)
			{
				return nullptr;
			}
			SessionState* session = store->session(jobId.left(separator));
			if (!session)
			{
				return nullptr;
			}
			PendingJob* job = session->job(jobId);
			if (!job)
			{
				// Recovered schema 3 sessions retain their original session-local job IDs.
				job = session->job(jobId.mid(separator + 1));
			}
			if (jobOut)
			{
				*jobOut = job;
			}
			return job ? session : nullptr;
		}
	} // namespace

	SessionController::SessionController(
		ProjectStore* projects, SessionStore* store, QObject* parent
	)
		: QObject(parent), m_projects(projects), m_store(store)
	{
		qRegisterMetaType<deck::CaptureRequest>("deck::CaptureRequest");
		qRegisterMetaType<deck::RecordingStartRequest>("deck::RecordingStartRequest");
		qRegisterMetaType<deck::RecordingStopRequest>("deck::RecordingStopRequest");
		qRegisterMetaType<deck::TranscriptionRequest>("deck::TranscriptionRequest");
		m_utcClock = []()
		{
			return QDateTime::currentDateTimeUtc();
		};
		m_localDay = []()
		{
			return QDate::currentDate().toString(Qt::ISODate);
		};
	}

	void SessionController::setClock(
		std::function<QDateTime()> utcNow, std::function<QString()> localDay
	)
	{
		if (utcNow)
		{
			m_utcClock = std::move(utcNow);
		}
		if (localDay)
		{
			m_localDay = std::move(localDay);
		}
	}

	void SessionController::setInteractiveCaptureSelection(bool enabled)
	{
		m_interactiveSelection = enabled;
	}

	QString SessionController::utcNowIso() const
	{
		return m_utcClock().toUTC().toString(Qt::ISODateWithMs);
	}

	QString SessionController::localDay() const
	{
		return m_localDay();
	}

	QString SessionController::now() const
	{
		return utcNowIso();
	}

	QString SessionController::nextObservationId(SessionState& session)
	{
		const QString id =
			QStringLiteral("%1").arg(session.m_nextObservationNumber++, 3, 10, QLatin1Char('0'));
		return id;
	}

	QString SessionController::nextMediaId(SessionState& session)
	{
		return QStringLiteral("media-%1").arg(session.m_nextMediaNumber++, 4, 10, QLatin1Char('0'));
	}

	QString SessionController::nextDraftId(SessionState& session)
	{
		return QStringLiteral("draft-%1").arg(session.m_nextDraftNumber++, 3, 10, QLatin1Char('0'));
	}

	QString SessionController::nextJobId(SessionState& session)
	{
		return scopedJobId(
			session,
			QStringLiteral("job-%1").arg(session.m_nextJobNumber++, 4, 10, QLatin1Char('0'))
		);
	}

	qint64 SessionController::nextSequence(SessionState& session)
	{
		return session.m_nextSequence++;
	}

	PendingJob& SessionController::addJob(SessionState& session, JobKind kind)
	{
		PendingJob job;
		job.m_id = nextJobId(session);
		job.m_sequence = nextSequence(session);
		job.m_kind = kind;
		job.m_status = QStringLiteral("pending");
		session.m_pendingJobs.append(job);
		return session.m_pendingJobs.last();
	}

	bool SessionController::save(SessionState& session, QString* errorOut)
	{
		QString error;
		if (!m_store->saveState(session, &error))
		{
			reportSaveFailure(error);
			if (errorOut)
			{
				*errorOut = error;
			}
			return false;
		}
		return true;
	}

	bool SessionController::saveCandidate(const SessionState& candidate, QString* errorOut)
	{
		QString error;
		if (!m_store->saveState(candidate, &error))
		{
			reportSaveFailure(error);
			if (errorOut)
			{
				*errorOut = error;
			}
			return false;
		}
		return true;
	}

	void SessionController::reportSaveFailure(const QString& error)
	{
		emit errorOccurred(QStringLiteral("Could not save session state: ") + error);
		notify(QStringLiteral("Save failed: ") + error, QStringLiteral("error"));
	}

	void SessionController::notify(const QString& text, const QString& kind)
	{
		emit notification(text, kind);
	}

	void SessionController::emitObservationUpdated(
		const SessionState& session, const QString& observationId
	)
	{
		emit observationUpdated(session.key(), observationId);
	}

	SessionState*
	SessionController::requireActive(const QString& project, int& statusCode, QString& error)
	{
		SessionState* active = m_store->activeSession();
		if (!active)
		{
			statusCode = 409;
			error = QStringLiteral("Start a playtest first");
			return nullptr;
		}
		if (!project.isEmpty() && project != active->m_project)
		{
			statusCode = 409;
			error = QStringLiteral("A different project is active");
			return nullptr;
		}
		return active;
	}

	void SessionController::maybeFinalize(SessionState& session, bool manualRetry)
	{
		if (session.m_status != SessionStatus::Finalizing || session.isBusy())
		{
			return;
		}
		const QString key = session.key();
		if (!manualRetry && m_finalizeRetryKeys.contains(key))
		{
			return;
		}
		SessionState candidate = session;
		candidate.m_status = SessionStatus::Complete;
		candidate.m_completedAt = now();
		QString error;
		if (!m_store->saveState(candidate, &error))
		{
			session.m_status = SessionStatus::Finalizing;
			session.m_completedAt.clear();
			m_finalizeRetryKeys.insert(key);
			reportSaveFailure(error);
			emit stateChanged();
			return;
		}
		m_finalizeRetryKeys.remove(key);
		session = candidate;
		notify(QStringLiteral("Session saved: ") + session.m_id, QStringLiteral("saved"));
		emit stateChanged();
	}

	void SessionController::markJobOutstanding(const QString& jobId)
	{
		if (!jobId.isEmpty())
		{
			m_outstandingJobs.insert(jobId);
		}
	}

	void SessionController::clearOutstandingJob(const QString& jobId)
	{
		if (jobId.isEmpty())
		{
			return;
		}
		m_outstandingJobs.remove(jobId);
		const qsizetype separator = jobId.lastIndexOf(QLatin1Char('/'));
		if (separator >= 0)
		{
			m_outstandingJobs.remove(jobId.mid(separator + 1));
		}
	}

	void SessionController::emitGitSnapshotRequest(const QString& jobId, const QString& repo)
	{
		markJobOutstanding(jobId);
		emit gitSnapshotRequested(jobId, repo);
	}

	void SessionController::emitCaptureRequest(const CaptureRequest& request)
	{
		markJobOutstanding(request.m_jobId);
		emit captureRequested(request);
	}

	void SessionController::emitRecordingStartRequest(const RecordingStartRequest& request)
	{
		markJobOutstanding(request.m_jobId);
		emit recordingStartRequested(request);
	}

	void SessionController::emitTranscriptionRequest(const TranscriptionRequest& request)
	{
		markJobOutstanding(request.m_jobId);
		emit transcriptionRequested(request);
	}

	QString SessionController::projectPrompt(const SessionState& session) const
	{
		if (session.m_hasProjectPrompt)
		{
			return session.m_projectPrompt;
		}
		const auto project = m_projects->project(session.m_project);
		return project ? project->m_prompt : QString();
	}

	QString SessionController::projectRepo(const SessionState& session) const
	{
		if (session.m_hasProjectRepo)
		{
			return session.m_projectRepo;
		}
		if (session.m_status == SessionStatus::Active)
		{
			const auto project = m_projects->project(session.m_project);
			return project ? project->m_repo : QString();
		}
		return {};
	}

	QString projectActionName(ProjectAction action)
	{
		switch (action)
		{
		case ProjectAction::EditMetadata:
			return QStringLiteral("edit-metadata");
		case ProjectAction::SetBoundary:
			return QStringLiteral("set-boundary");
		case ProjectAction::ClearBoundary:
			return QStringLiteral("clear-boundary");
		case ProjectAction::RemoveProject:
			return QStringLiteral("remove-project");
		}
		return QStringLiteral("edit-metadata");
	}

	QJsonObject ProjectConflict::toJson() const
	{
		QJsonObject object;
		object.insert(QStringLiteral("action"), m_action);
		object.insert(QStringLiteral("project"), m_project);
		object.insert(QStringLiteral("blocked"), m_blocked);
		if (!m_reason.isEmpty())
		{
			object.insert(QStringLiteral("reason"), m_reason);
		}
		if (!m_sessionKey.isEmpty())
		{
			object.insert(QStringLiteral("sessionKey"), m_sessionKey);
		}
		if (!m_sessionId.isEmpty())
		{
			object.insert(QStringLiteral("sessionId"), m_sessionId);
		}
		if (!m_jobId.isEmpty())
		{
			object.insert(QStringLiteral("jobId"), m_jobId);
		}
		if (!m_jobKind.isEmpty())
		{
			object.insert(QStringLiteral("jobKind"), m_jobKind);
		}
		if (!m_jobStatus.isEmpty())
		{
			object.insert(QStringLiteral("jobStatus"), m_jobStatus);
		}
		if (!m_observationId.isEmpty())
		{
			object.insert(QStringLiteral("observationId"), m_observationId);
		}
		if (m_orphaned)
		{
			object.insert(QStringLiteral("orphaned"), true);
		}
		return object;
	}

	bool SessionController::jobIsLive(const SessionState& session, const PendingJob& job) const
	{
		const QString scoped = scopedJobId(session, job.m_id);
		if (m_outstandingJobs.contains(job.m_id) || m_outstandingJobs.contains(scoped))
		{
			return true;
		}
		if (m_editDrafts.contains(job.m_id) || m_editDrafts.contains(scoped))
		{
			return true;
		}
		if (m_activeRecording.m_active &&
			(m_activeRecording.m_jobId == job.m_id || m_activeRecording.m_jobId == scoped))
		{
			return true;
		}
		const auto* active = m_store->activeSession();
		return active && active->key() == session.key();
	}

	QString SessionController::jobActivityState(const SessionState& session, const PendingJob& job) const
	{
		if (jobIsLive(session, job))
		{
			return QStringLiteral("live");
		}
		if (session.m_status == SessionStatus::Finalizing)
		{
			return QStringLiteral("recovering");
		}
		if (session.m_status != SessionStatus::Complete)
		{
			return QStringLiteral("uncertain");
		}
		if (job.m_kind == JobKind::Transcription)
		{
			if (const Observation* observation = session.observation(job.m_observationId))
			{
				if (observation->m_transcriptStatus == QStringLiteral("queued") ||
					observation->m_transcriptStatus == QStringLiteral("transcribing"))
				{
					return QStringLiteral("resumable");
				}
			}
		}
		if (job.m_kind == JobKind::DraftTranscription)
		{
			if (const BugDraft* draft = session.draft(job.m_draftId))
			{
				for (const auto& take : draft->m_takes)
				{
					if (take.m_id == job.m_takeId &&
						(take.m_status == QStringLiteral("queued") ||
						 take.m_status == QStringLiteral("transcribing")))
					{
						return QStringLiteral("resumable");
					}
				}
			}
		}
		return QStringLiteral("orphaned");
	}

	QString SessionController::conflictJobKind(const PendingJob& job) const
	{
		return jobKindName(job.m_kind);
	}

	ProjectConflict SessionController::projectConflict(
		const QString& projectId, ProjectAction action
	) const
	{
		ProjectConflict conflict;
		conflict.m_action = projectActionName(action);
		conflict.m_project = projectId;
		if (!ProjectStore::validId(projectId) || !m_projects->project(projectId))
		{
			conflict.m_blocked = true;
			conflict.m_reason = QStringLiteral("Project not found");
			return conflict;
		}
		if (action != ProjectAction::RemoveProject)
		{
			return conflict;
		}

		if (const auto* active = m_store->activeSession())
		{
			if (active->m_project == projectId)
			{
				conflict.m_blocked = true;
				conflict.m_reason =
					QStringLiteral("Cannot remove project while its session is active");
				conflict.m_sessionKey = active->key();
				conflict.m_sessionId = active->m_id;
				return conflict;
			}
		}

		const auto sessions = m_store->sessions();
		for (auto it = sessions.constBegin(); it != sessions.constEnd(); ++it)
		{
			const SessionState& session = it.value();
			if (session.m_project != projectId)
			{
				continue;
			}
			if (!session.m_drafts.isEmpty())
			{
				conflict.m_blocked = true;
				conflict.m_reason = QStringLiteral("Cannot remove project while a bug draft is "
												   "unresolved for session %1")
										.arg(session.m_id);
				conflict.m_sessionKey = session.key();
				conflict.m_sessionId = session.m_id;
				conflict.m_jobKind = QStringLiteral("draft");
				conflict.m_jobStatus = session.m_drafts.constFirst().m_status;
				return conflict;
			}
			for (const auto& job : session.m_pendingJobs)
			{
				const QString scoped = scopedJobId(session, job.m_id);
				if (job.m_kind == JobKind::Capture &&
					(m_editDrafts.contains(job.m_id) || m_editDrafts.contains(scoped)))
				{
					conflict.m_blocked = true;
					conflict.m_reason = QStringLiteral("Cannot remove project while the image "
													   "editor is open for session %1")
											.arg(session.m_id);
					conflict.m_sessionKey = session.key();
					conflict.m_sessionId = session.m_id;
					conflict.m_jobId = job.m_id;
					conflict.m_jobKind = conflictJobKind(job);
					conflict.m_jobStatus = job.m_status;
					conflict.m_observationId = job.m_observationId;
					return conflict;
				}
			}
			for (const auto& job : session.m_pendingJobs)
			{
				if (job.m_status != QStringLiteral("pending") &&
					job.m_status != QStringLiteral("running"))
				{
					continue;
				}
				const QString state = jobActivityState(session, job);
				conflict.m_blocked = true;
				conflict.m_reason = jobConflictMessage(session, job);
				conflict.m_sessionKey = session.key();
				conflict.m_sessionId = session.m_id;
				conflict.m_jobId = job.m_id;
				conflict.m_jobKind = conflictJobKind(job);
				conflict.m_jobStatus = job.m_status;
				conflict.m_observationId = job.m_observationId;
				conflict.m_orphaned = state == QStringLiteral("orphaned");
				return conflict;
			}
			if (session.m_status == SessionStatus::Finalizing)
			{
				conflict.m_blocked = true;
				conflict.m_reason = QStringLiteral("Cannot remove project while session %1 is "
												   "still recovering")
										.arg(session.m_id);
				conflict.m_sessionKey = session.key();
				conflict.m_sessionId = session.m_id;
				return conflict;
			}
		}
		return conflict;
	}

	QJsonArray SessionController::projectActivity() const
	{
		QJsonArray records;
		const auto sessions = m_store->sessions();
		for (auto it = sessions.constBegin(); it != sessions.constEnd(); ++it)
		{
			const SessionState& session = it.value();
			for (const auto& job : session.m_pendingJobs)
			{
				if (job.m_status != QStringLiteral("pending") &&
					job.m_status != QStringLiteral("running"))
				{
					continue;
				}
				const QString state = jobActivityState(session, job);
				QJsonObject record;
				record.insert(QStringLiteral("project"), session.m_project);
				record.insert(QStringLiteral("sessionKey"), session.key());
				record.insert(QStringLiteral("sessionId"), session.m_id);
				record.insert(QStringLiteral("jobId"), job.m_id);
				record.insert(QStringLiteral("kind"), jobKindName(job.m_kind));
				record.insert(QStringLiteral("kindLabel"), jobKindLabel(job.m_kind));
				record.insert(QStringLiteral("status"), job.m_status);
				record.insert(QStringLiteral("state"), state);
				record.insert(QStringLiteral("orphaned"), state == QStringLiteral("orphaned"));
				if (!job.m_observationId.isEmpty())
				{
					record.insert(QStringLiteral("observationId"), job.m_observationId);
				}
				records.append(record);
			}
			for (const auto& draft : session.m_drafts)
			{
				QJsonObject record;
				record.insert(QStringLiteral("project"), session.m_project);
				record.insert(QStringLiteral("sessionKey"), session.key());
				record.insert(QStringLiteral("sessionId"), session.m_id);
				record.insert(QStringLiteral("kind"), QStringLiteral("draft"));
				record.insert(QStringLiteral("status"), draft.m_status);
				record.insert(QStringLiteral("state"), QStringLiteral("live"));
				record.insert(QStringLiteral("draftId"), draft.m_id);
				records.append(record);
			}
		}
		return records;
	}

	bool SessionController::setBoundaryInternal(
		const QString& projectId,
		const CaptureBoundaryConfig* boundary,
		std::optional<quint64> expectedGeneration,
		QString* error
	)
	{
		const ProjectConflict conflict = projectConflict(
			projectId, boundary ? ProjectAction::SetBoundary : ProjectAction::ClearBoundary
		);
		if (conflict.m_blocked)
		{
			if (error)
			{
				*error = conflict.m_reason;
			}
			return false;
		}
		const quint64 current = m_boundaryGenerations.value(projectId, 0);
		if (expectedGeneration && *expectedGeneration != current)
		{
			if (error)
			{
				*error = QStringLiteral(
					"The capture area changed while it was being selected. Try again."
				);
			}
			return false;
		}
		QString localError;
		const bool ok = boundary
			? m_projects->updateBoundary(projectId, *boundary, &localError)
			: m_projects->clearBoundary(projectId, &localError);
		if (!ok)
		{
			if (error)
			{
				*error = localError;
			}
			return false;
		}
		m_boundaryGenerations.insert(projectId, ++m_nextBoundaryGeneration);
		emit projectsChanged();
		return true;
	}

	bool SessionController::setProjectBoundary(
		const QString& projectId,
		const CaptureBoundaryConfig& boundary,
		std::optional<quint64> expectedGeneration,
		QString* error
	)
	{
		return setBoundaryInternal(projectId, &boundary, expectedGeneration, error);
	}

	bool SessionController::clearProjectBoundary(const QString& projectId, QString* error)
	{
		return setBoundaryInternal(projectId, nullptr, std::nullopt, error);
	}

	quint64 SessionController::projectBoundaryGeneration(const QString& projectId) const
	{
		return m_boundaryGenerations.value(projectId, 0);
	}

	void SessionController::setCaptureAreaSelectionActive(bool active, const QString& projectId)
	{
		m_captureAreaSelectionActive = active;
		m_captureAreaProject = active ? projectId : QString();
	}

	bool SessionController::isCaptureAreaSelectionActive() const
	{
		return m_captureAreaSelectionActive;
	}

	void SessionController::setProjectDialogOpen(bool open)
	{
		m_projectDialogOpen = open;
	}

	bool SessionController::isProjectDialogOpen() const
	{
		return m_projectDialogOpen;
	}

	CommandResult SessionController::createProject(const ProjectConfig& project)
	{
		QString error;
		if (!m_projects->createProject(project, &error))
		{
			return CommandResult::failure(
				409, error.isEmpty() ? QStringLiteral("Could not create project") : error, {}
			);
		}
		emit projectsChanged();
		return CommandResult::success({}, QJsonObject());
	}

	CommandResult SessionController::updateProject(const ProjectConfig& project)
	{
		const ProjectConflict conflict = projectConflict(project.m_id, ProjectAction::EditMetadata);
		if (conflict.m_blocked)
		{
			return CommandResult::failure(409, conflict.m_reason, {});
		}
		QString error;
		if (!m_projects->updateProject(project, false, &error))
		{
			return CommandResult::failure(
				409, error.isEmpty() ? QStringLiteral("Could not update project") : error, {}
			);
		}
		emit projectsChanged();
		return CommandResult::success({}, QJsonObject());
	}

	CommandResult SessionController::updateProject(const ProjectConfig& project, bool clearBoundary)
	{
		const ProjectConflict metadataConflict =
			projectConflict(project.m_id, ProjectAction::EditMetadata);
		if (metadataConflict.m_blocked)
		{
			return CommandResult::failure(409, metadataConflict.m_reason, {});
		}
		if (clearBoundary)
		{
			const ProjectConflict boundaryConflict =
				projectConflict(project.m_id, ProjectAction::ClearBoundary);
			if (boundaryConflict.m_blocked)
			{
				return CommandResult::failure(409, boundaryConflict.m_reason, {});
			}
		}
		QString error;
		if (!m_projects->updateProject(project, clearBoundary, &error))
		{
			return CommandResult::failure(
				409, error.isEmpty() ? QStringLiteral("Could not update project") : error, {}
			);
		}
		if (clearBoundary)
		{
			m_boundaryGenerations.insert(project.m_id, ++m_nextBoundaryGeneration);
		}
		emit projectsChanged();
		return CommandResult::success({}, QJsonObject());
	}

	CommandResult SessionController::importLegacyConfiguration(const QString& legacyFile)
	{
		if (const auto* active = m_store->activeSession())
		{
			Q_UNUSED(active);
			return CommandResult::failure(
				409, QStringLiteral("End the active session before importing configuration"), {}
			);
		}
		const auto sessions = m_store->sessions();
		for (auto it = sessions.constBegin(); it != sessions.constEnd(); ++it)
		{
			if (!it.value().m_drafts.isEmpty())
			{
				return CommandResult::failure(
					409, QStringLiteral("Resolve bug drafts before importing configuration"), {}
				);
			}
			for (const auto& job : it.value().m_pendingJobs)
			{
				if (job.m_status == QStringLiteral("pending") ||
					job.m_status == QStringLiteral("running"))
				{
					return CommandResult::failure(
						409,
						QStringLiteral("Wait for outstanding jobs before importing configuration"),
						{}
					);
				}
			}
		}
		QString error;
		if (!m_projects->loadLegacy(legacyFile, m_projects->dataDirectory(), &error))
		{
			return CommandResult::failure(
				400, error.isEmpty() ? QStringLiteral("Could not import configuration") : error, {}
			);
		}
		emit projectsChanged();
		return CommandResult::success({}, QJsonObject());
	}

	CommandResult SessionController::removeProject(const QString& id)
	{
		const ProjectConflict conflict = projectConflict(id, ProjectAction::RemoveProject);
		if (conflict.m_blocked)
		{
			return CommandResult::failure(409, conflict.m_reason, {});
		}
		QString error;
		if (!m_projects->removeProject(id, &error))
		{
			return CommandResult::failure(
				409, error.isEmpty() ? QStringLiteral("Could not remove project") : error, {}
			);
		}
		m_boundaryGenerations.remove(id);
		emit projectsChanged();
		return CommandResult::success({}, QJsonObject());
	}

	CommandResult SessionController::execute(const Command& command)
	{
		if (m_shuttingDown)
		{
			return CommandResult::failure(
				503, QStringLiteral("Application is shutting down"), command.m_requestId
			);
		}
		if (m_projectDialogOpen && command.m_type == CommandType::StartSession)
		{
			return CommandResult::failure(
				409,
				QStringLiteral("Close the Manage Projects dialog before starting a session"),
				command.m_requestId
			);
		}
		if (!command.m_requestId.isEmpty() && m_results.contains(command.m_requestId))
		{
			CommandResult cached = m_results.value(command.m_requestId);
			cached.m_stale = true;
			return cached;
		}
		CommandResult result;
		switch (command.m_type)
		{
		case CommandType::StartSession:
			result = startSession(command);
			break;
		case CommandType::EndSession:
			result = endSession(command);
			break;
		case CommandType::ToggleNote:
			result = toggleNote(command);
			break;
		case CommandType::CaptureScreenshot:
			result = captureScreenshot(command);
			break;
		case CommandType::DrawAndSave:
		{
			Command draw = command;
			draw.m_kind = ObservationKind::Screenshot;
			draw.m_editAfterCapture = true;
			result = captureScreenshot(draw);
			break;
		}
		case CommandType::ReportBug:
			result = reportBug(command);
			break;
		case CommandType::DictateField:
			result = dictateField(command);
			break;
		case CommandType::StopFieldDictation:
			result = stopFieldDictation(command);
			break;
		case CommandType::SaveBugDraft:
			result = saveBugDraft(command);
			break;
		case CommandType::SaveBug:
			result = saveBug(command);
			break;
		case CommandType::DiscardBugDraft:
			result = discardBugDraft(command);
			break;
		case CommandType::RetryDraftTake:
			result = retryDraftTakeCommand(command);
			break;
		case CommandType::RetryTranscription:
			result = retryTranscription(command);
			break;
		case CommandType::RetrySave:
			if (!retrySavePending() || retrySave())
			{
				result = CommandResult::success(command.m_requestId, statusJson());
			}
			else
			{
				result = CommandResult::failure(
					500, QStringLiteral("Could not save pending session state"), command.m_requestId
				);
			}
			break;
		case CommandType::Show:
			emit visibilityRequested(true);
			result = CommandResult::success(command.m_requestId);
			break;
		case CommandType::Hide:
			emit visibilityRequested(false);
			result = CommandResult::success(command.m_requestId);
			break;
		case CommandType::Status:
			result = CommandResult::success(command.m_requestId, statusJson());
			break;
		default:
			result = implementLater(command);
			break;
		}
		if (!command.m_requestId.isEmpty())
		{
			m_results.insert(command.m_requestId, result);
		}
		return result;
	}

	CommandResult SessionController::startSession(const Command& command)
	{
		if (!ProjectStore::validId(command.m_project))
		{
			return CommandResult::failure(
				400, QStringLiteral("Unknown project"), command.m_requestId
			);
		}
		const auto project = m_projects->project(command.m_project);
		if (!project)
		{
			return CommandResult::failure(
				400, QStringLiteral("Unknown project"), command.m_requestId
			);
		}
		if (m_store->activeSession())
		{
			return CommandResult::failure(
				409, QStringLiteral("A playtest is already active"), command.m_requestId
			);
		}
		QString error;
		QString sessionId;
		const QString directory =
			m_store->createSessionDirectory(project->m_id, localDay(), &sessionId, &error);
		if (directory.isEmpty())
		{
			return CommandResult::failure(
				500,
				error.isEmpty() ? QStringLiteral("Cannot create session") : error,
				command.m_requestId
			);
		}
		SessionState session;
		session.m_schema = 3;
		session.m_project = project->m_id;
		session.m_id = sessionId;
		session.m_label = project->m_label;
		session.m_projectPrompt = project->m_prompt;
		session.m_hasProjectPrompt = true;
		session.m_projectRepo = project->m_repo;
		session.m_hasProjectRepo = true;
		session.m_startedAt = now();
		session.m_status = SessionStatus::Active;
		PendingJob& gitJob = addJob(session, JobKind::Git);
		const QString gitJobId = gitJob.m_id;
		const bool hasRepo = !project->m_repo.isEmpty();
		if (!hasRepo)
		{
			gitJob.m_status = QStringLiteral("failed");
			gitJob.m_error = QStringLiteral("No Git repository configured");
			session.m_gitStatus = QStringLiteral("unavailable");
		}
		m_store->addSession(session);
		m_store->setActiveSession(session.key());
		m_store->setLatestSession(session.key());
		SessionState* stored = m_store->session(session.key());
		if (!stored)
		{
			return CommandResult::failure(
				500, QStringLiteral("Session could not be stored"), command.m_requestId
			);
		}
		if (!save(*stored))
		{
			m_store->removeSession(session.key());
			m_store->setActiveSession({});
			return CommandResult::failure(
				500, QStringLiteral("Session save failed"), command.m_requestId
			);
		}
		if (hasRepo)
		{
			emitGitSnapshotRequest(gitJobId, project->m_repo);
		}
		emit activeSessionChanged();
		emit stateChanged();
		notify(QStringLiteral("Playtest started: ") + project->m_label, QStringLiteral("start"));
		return CommandResult::success(command.m_requestId, describeSession(*stored));
	}

	CommandResult SessionController::endSession(const Command& command)
	{
		int statusCode = 200;
		QString error;
		SessionState* session = requireActive(command.m_project, statusCode, error);
		if (!session)
		{
			return CommandResult::failure(statusCode, error, command.m_requestId);
		}
		if (m_activeRecording.m_active && m_activeRecording.m_draftTake &&
			m_activeRecording.m_sessionKey == session->key())
		{
			if (BugDraft* draft = session->draft(m_activeRecording.m_draftId))
			{
				stopDraftTake(*session, *draft);
			}
		}
		QStringList savingDraftIds;
		for (auto& draft : session->m_drafts)
		{
			if (draft.m_status == QStringLiteral("open") ||
				draft.m_status == QStringLiteral("saving"))
			{
				draft.m_status = QStringLiteral("saving");
				savingDraftIds.append(draft.m_id);
			}
		}
		if (m_activeRecording.m_active && !m_activeRecording.m_draftTake &&
			m_activeRecording.m_sessionKey == session->key())
		{
			stopActiveRecording(*session);
		}
		clearSuspendedNote();
		m_suspendedExpectsRecording = false;
		session->m_endedAt = now();
		session->m_status = SessionStatus::Finalizing;
		m_store->setActiveSession({});
		const QString sessionKey = session->key();
		QString saveError;
		if (!save(*session, &saveError))
		{
			m_finalizeRetryKeys.insert(sessionKey);
			emit activeSessionChanged();
			emit stateChanged();
			return CommandResult::failure(
				500,
				QStringLiteral("Could not save session state: ") + saveError,
				command.m_requestId
			);
		}
		for (const QString& draftId : savingDraftIds)
		{
			if (BugDraft* draft = session->draft(draftId))
			{
				if (draft->m_status == QStringLiteral("saving"))
				{
					if (!maybeCommitSavingDraft(*session, *draft))
					{
						m_finalizeRetryKeys.insert(sessionKey);
						emit draftClosed(sessionKey, draftId);
						emit stateChanged();
						return CommandResult::failure(
							500,
							QStringLiteral("Could not save bug draft while ending session"),
							command.m_requestId
						);
					}
				}
			}
			emit draftClosed(sessionKey, draftId);
		}
		maybeFinalize(*session);
		emit activeSessionChanged();
		emit stateChanged();
		if (m_finalizeRetryKeys.contains(sessionKey))
		{
			return CommandResult::failure(
				500, QStringLiteral("Could not save completed session state"), command.m_requestId
			);
		}
		return CommandResult::success(command.m_requestId, describeSession(*session));
	}

	void SessionController::stopActiveRecording(SessionState& session)
	{
		if (!m_activeRecording.m_active || m_activeRecording.m_sessionKey != session.key())
		{
			return;
		}
		Observation* observation = session.observation(m_activeRecording.m_observationId);
		if (!observation || observation->m_recordingStatus == QStringLiteral("stopping"))
		{
			return;
		}
		observation->m_recordingStatus = QStringLiteral("stopping");
		for (auto& segment : observation->m_audioSegments)
		{
			if (segment.m_id == m_activeRecording.m_jobId)
			{
				segment.m_status = QStringLiteral("stopping");
			}
		}
		save(session);
		RecordingStopRequest request;
		request.m_jobId = m_activeRecording.m_jobId;
		request.m_sessionKey = m_activeRecording.m_sessionKey;
		request.m_observationId = m_activeRecording.m_observationId;
		request.m_draftId = m_activeRecording.m_draftId;
		request.m_takeId = m_activeRecording.m_takeId;
		emit recordingStopRequested(request);
		emitObservationUpdated(session, observation->m_id);
		notify(
			QStringLiteral("Recording stopped; transcription will follow"), QStringLiteral("stop")
		);
	}

	CommandResult SessionController::toggleNote(const Command& command)
	{
		int statusCode = 200;
		QString error;
		SessionState* session = requireActive(command.m_project, statusCode, error);
		if (!session)
		{
			return CommandResult::failure(statusCode, error, command.m_requestId);
		}
		if (findOpenDraft(*session))
		{
			return CommandResult::failure(
				409, QStringLiteral("Finish or save the bug draft first"), command.m_requestId
			);
		}
		if (command.m_kind != ObservationKind::Observation &&
			command.m_kind != ObservationKind::Positive)
		{
			return CommandResult::failure(
				400, QStringLiteral("Unknown observation kind"), command.m_requestId
			);
		}
		if (m_activeRecording.m_active)
		{
			if (m_activeRecording.m_sessionKey != session->key())
			{
				return CommandResult::failure(
					409, QStringLiteral("Previous recording is stopping"), command.m_requestId
				);
			}
			Observation* current = session->observation(m_activeRecording.m_observationId);
			if (!current || current->m_recordingStatus == QStringLiteral("stopping"))
			{
				return CommandResult::failure(
					409, QStringLiteral("Previous recording is stopping"), command.m_requestId
				);
			}
			m_suspendedExpectsRecording = false;
			clearSuspendedNote();
			stopActiveRecording(*session);
			QJsonObject payload;
			payload.insert(QStringLiteral("recording"), false);
			payload.insert(QStringLiteral("id"), current->m_id);
			payload.insert(QStringLiteral("status"), QStringLiteral("stopping"));
			return CommandResult::success(command.m_requestId, payload);
		}

		Observation observation;
		observation.m_id = nextObservationId(*session);
		observation.m_sequence = nextSequence(*session);
		observation.m_kind = command.m_kind;
		observation.m_capturedAt = now();
		observation.m_gitStatus = QStringLiteral("pending");
		observation.m_recordingStatus = QStringLiteral("recording");
		observation.m_transcriptStatus = QStringLiteral("waiting");
		const QString audioPath =
			QStringLiteral("audio/") + observation.m_id + QStringLiteral(".wav");
		observation.m_audioPath = audioPath;
		PendingJob& recordingJob = addJob(*session, JobKind::Recording);
		recordingJob.m_observationId = observation.m_id;
		recordingJob.m_destination = audioPath;
		recordingJob.m_audioPath = audioPath;
		const QString recordingJobId = recordingJob.m_id;
		AudioSegment segment;
		segment.m_id = recordingJobId;
		segment.m_path = audioPath;
		segment.m_startedAt = observation.m_capturedAt;
		segment.m_status = QStringLiteral("recording");
		observation.m_audioSegments.append(segment);

		const QString repo = projectRepo(*session);
		const bool hasRepo = !repo.isEmpty();
		PendingJob& gitJob = addJob(*session, JobKind::Git);
		gitJob.m_observationId = observation.m_id;
		const QString gitJobId = gitJob.m_id;
		if (!hasRepo)
		{
			gitJob.m_status = QStringLiteral("failed");
			gitJob.m_error = QStringLiteral("No Git repository configured");
			observation.m_gitStatus = QStringLiteral("unavailable");
		}
		session->m_observations.append(observation);
		save(*session);

		m_activeRecording.m_active = true;
		m_activeRecording.m_draftTake = false;
		m_activeRecording.m_sessionKey = session->key();
		m_activeRecording.m_observationId = observation.m_id;
		m_activeRecording.m_draftId.clear();
		m_activeRecording.m_takeId.clear();
		m_activeRecording.m_jobId = recordingJobId;

		emit observationAdded(session->key(), observation.m_id);
		if (hasRepo)
		{
			emitGitSnapshotRequest(gitJobId, repo);
		}
		RecordingStartRequest request;
		request.m_jobId = recordingJobId;
		request.m_sessionKey = session->key();
		request.m_observationId = observation.m_id;
		request.m_relativePath = audioPath;
		request.m_destination = m_store->absoluteMediaPath(*session, audioPath);
		request.m_maxSeconds = m_projects->recording().m_maxSeconds;
		emitRecordingStartRequest(request);
		emit stateChanged();
		notify(
			QStringLiteral("Recording ") + observationKindName(observation.m_kind) +
				QLatin1Char(' ') + observation.m_id,
			QStringLiteral("start")
		);

		QJsonObject payload;
		payload.insert(QStringLiteral("recording"), true);
		payload.insert(QStringLiteral("id"), observation.m_id);
		return CommandResult::success(command.m_requestId, payload);
	}

	CommandResult SessionController::captureScreenshot(const Command& command)
	{
		int statusCode = 200;
		QString error;
		SessionState* session = requireActive(command.m_project, statusCode, error);
		if (!session)
		{
			return CommandResult::failure(statusCode, error, command.m_requestId);
		}
		if (m_captureAreaSelectionActive)
		{
			return CommandResult::failure(
				409,
				QStringLiteral("Finish or cancel the capture area selection first"),
				command.m_requestId
			);
		}
		if (findOpenDraft(*session))
		{
			return CommandResult::failure(
				409, QStringLiteral("Finish or save the bug draft first"), command.m_requestId
			);
		}
		ObservationKind kind = command.m_kind;
		if (kind == ObservationKind::Observation)
		{
			kind = ObservationKind::Screenshot;
		}
		if (kind != ObservationKind::Screenshot && kind != ObservationKind::Bookmark)
		{
			return CommandResult::failure(
				400, QStringLiteral("Unknown screenshot kind"), command.m_requestId
			);
		}
		Observation* attachedObservation = nullptr;
		bool attached = false;
		if (m_activeRecording.m_active && !m_activeRecording.m_draftTake &&
			m_activeRecording.m_sessionKey == session->key())
		{
			Observation* candidate = session->observation(m_activeRecording.m_observationId);
			if (candidate && candidate->m_recordingStatus == QStringLiteral("recording"))
			{
				attachedObservation = candidate;
				attached = true;
			}
		}
		bool createdObservation = false;
		Observation* observation = attachedObservation;
		QString gitJobId;
		const QString repo = projectRepo(*session);
		const bool hasRepo = !repo.isEmpty();
		if (!observation)
		{
			Observation created;
			created.m_id = nextObservationId(*session);
			created.m_sequence = nextSequence(*session);
			created.m_kind = kind;
			created.m_capturedAt = now();
			created.m_gitStatus = QStringLiteral("pending");
			created.m_recordingStatus = QStringLiteral("none");
			created.m_transcriptStatus = QStringLiteral("none");
			PendingJob& gitJob = addJob(*session, JobKind::Git);
			gitJob.m_observationId = created.m_id;
			gitJobId = gitJob.m_id;
			if (!hasRepo)
			{
				gitJob.m_status = QStringLiteral("failed");
				gitJob.m_error = QStringLiteral("No Git repository configured");
				created.m_gitStatus = QStringLiteral("unavailable");
			}
			session->m_observations.append(created);
			observation = &session->m_observations.last();
			createdObservation = true;
		}

		ScreenshotRecord shot;
		shot.m_id = nextMediaId(*session);
		shot.m_kind = kind;
		shot.m_capturedAt = now();
		shot.m_status = QStringLiteral("pending");
		if (attached || !observation->m_screenshots.isEmpty())
		{
			shot.m_path = QStringLiteral("screenshots/%1-%2.png")
							  .arg(observation->m_id)
							  .arg(observation->m_screenshots.size() + 1, 3, 10, QLatin1Char('0'));
		}
		else
		{
			shot.m_path =
				QStringLiteral("screenshots/") + observation->m_id + QStringLiteral(".png");
		}
		observation->m_screenshots.append(shot);

		PendingJob& captureJob = addJob(*session, JobKind::Capture);
		captureJob.m_observationId = observation->m_id;
		captureJob.m_screenshotId = shot.m_id;
		captureJob.m_destination = shot.m_path;
		captureJob.m_editAfterCapture = command.m_editAfterCapture;
		const QString captureJobId = captureJob.m_id;
		save(*session);

		if (createdObservation)
		{
			emit observationAdded(session->key(), observation->m_id);
			if (hasRepo)
			{
				emitGitSnapshotRequest(gitJobId, repo);
			}
		}
		CaptureRequest request;
		request.m_jobId = captureJobId;
		request.m_sessionKey = session->key();
		request.m_project = session->m_project;
		request.m_observationId = observation->m_id;
		request.m_screenshotId = shot.m_id;
		request.m_relativePath = shot.m_path;
		request.m_destination = m_store->absoluteMediaPath(*session, shot.m_path);
		request.m_interactiveSelection = m_interactiveSelection;
		request.m_boundaryGeneration = projectBoundaryGeneration(session->m_project);
		const auto boundary = m_projects->boundary(session->m_project);
		if (boundary)
		{
			request.m_boundary = *boundary;
			request.m_hasBoundary = true;
		}
		emitCaptureRequest(request);
		emit stateChanged();

		QJsonObject payload;
		payload.insert(QStringLiteral("id"), observation->m_id);
		payload.insert(QStringLiteral("recording"), attached);
		payload.insert(QStringLiteral("screenshot"), shot.m_path);
		payload.insert(QStringLiteral("screenshotId"), shot.m_id);
		payload.insert(QStringLiteral("jobId"), captureJobId);
		return CommandResult::success(command.m_requestId, payload);
	}

	BugDraft* SessionController::findOpenDraft(SessionState& session, const QString& draftId)
	{
		if (!draftId.isEmpty())
		{
			BugDraft* draft = session.draft(draftId);
			if (draft &&
				(draft->m_status == QStringLiteral("open") ||
				 draft->m_status == QStringLiteral("saving")))
			{
				return draft;
			}
			return nullptr;
		}
		for (auto& draft : session.m_drafts)
		{
			if (draft.m_status == QStringLiteral("open"))
			{
				return &draft;
			}
		}
		return nullptr;
	}

	const BugDraft*
	SessionController::findOpenDraft(const SessionState& session, const QString& draftId) const
	{
		if (!draftId.isEmpty())
		{
			const BugDraft* draft = session.draft(draftId);
			if (draft &&
				(draft->m_status == QStringLiteral("open") ||
				 draft->m_status == QStringLiteral("saving")))
			{
				return draft;
			}
			return nullptr;
		}
		for (const auto& draft : session.m_drafts)
		{
			if (draft.m_status == QStringLiteral("open"))
			{
				return &draft;
			}
		}
		return nullptr;
	}

	QString SessionController::openDraftId() const
	{
		const SessionState* session = m_store->activeSession();
		if (!session)
		{
			return {};
		}
		const BugDraft* draft = findOpenDraft(*session);
		return draft ? draft->m_id : QString();
	}

	bool SessionController::draftHasPendingTakes(const BugDraft& draft) const
	{
		for (const auto& take : draft.m_takes)
		{
			if (take.m_status == QStringLiteral("recording") ||
				take.m_status == QStringLiteral("stopping") ||
				take.m_status == QStringLiteral("queued") ||
				take.m_status == QStringLiteral("transcribing"))
			{
				return true;
			}
		}
		return false;
	}

	QString SessionController::draftFieldText(const BugDraft& draft, const QString& fieldId) const
	{
		if (fieldId == QStringLiteral("title"))
		{
			return draft.m_title;
		}
		if (fieldId == QStringLiteral("comments"))
		{
			return draft.m_comments;
		}
		if (fieldId == QStringLiteral("severity"))
		{
			return draft.m_details.m_severity;
		}
		if (fieldId == QStringLiteral("system"))
		{
			return draft.m_details.m_system;
		}
		if (fieldId == QStringLiteral("steps"))
		{
			return draft.m_details.m_steps;
		}
		if (fieldId == QStringLiteral("expected"))
		{
			return draft.m_details.m_expected;
		}
		if (fieldId == QStringLiteral("actual"))
		{
			return draft.m_details.m_actual;
		}
		return {};
	}

	void SessionController::setDraftFieldText(
		BugDraft& draft, const QString& fieldId, const QString& text
	)
	{
		if (fieldId == QStringLiteral("title"))
		{
			draft.m_title = text;
		}
		else if (fieldId == QStringLiteral("comments"))
		{
			draft.m_comments = text;
		}
		else if (fieldId == QStringLiteral("severity"))
		{
			draft.m_details.m_severity = text;
		}
		else if (fieldId == QStringLiteral("system"))
		{
			draft.m_details.m_system = text;
		}
		else if (fieldId == QStringLiteral("steps"))
		{
			draft.m_details.m_steps = text;
		}
		else if (fieldId == QStringLiteral("expected"))
		{
			draft.m_details.m_expected = text;
		}
		else if (fieldId == QStringLiteral("actual"))
		{
			draft.m_details.m_actual = text;
		}
	}

	void SessionController::insertIntoDraftField(
		BugDraft& draft, const QString& fieldId, int position, const QString& text
	)
	{
		QString current = draftFieldText(draft, fieldId);
		const int clamped = qBound(0, position < 0 ? current.size() : position, current.size());
		current.insert(clamped, text);
		setDraftFieldText(draft, fieldId, current);
	}

	CommandResult SessionController::reportBug(const Command& command)
	{
		int statusCode = 200;
		QString error;
		SessionState* session = requireActive(command.m_project, statusCode, error);
		if (!session)
		{
			return CommandResult::failure(statusCode, error, command.m_requestId);
		}
		if (m_captureAreaSelectionActive)
		{
			return CommandResult::failure(
				409,
				QStringLiteral("Finish or cancel the capture area selection first"),
				command.m_requestId
			);
		}
		for (const auto& existing : session->m_drafts)
		{
			if (existing.m_status == QStringLiteral("saving"))
			{
				return CommandResult::failure(
					409, QStringLiteral("The bug draft is still saving"), command.m_requestId
				);
			}
			if (existing.m_status == QStringLiteral("open"))
			{
				emit draftDialogRequested(session->key(), existing.m_id);
				QJsonObject payload;
				payload.insert(QStringLiteral("draftId"), existing.m_id);
				payload.insert(QStringLiteral("existing"), true);
				return CommandResult::success(command.m_requestId, payload);
			}
		}
		BugDraft draft;
		draft.m_id = nextDraftId(*session);
		draft.m_sequence = nextSequence(*session);
		draft.m_status = QStringLiteral("open");
		draft.m_createdAt = now();
		draft.m_gitStatus = QStringLiteral("pending");
		draft.m_capture.m_id = nextMediaId(*session);
		draft.m_capture.m_capturedAt = draft.m_createdAt;
		draft.m_capture.m_status = QStringLiteral("pending");
		draft.m_capture.m_path = QStringLiteral("drafts/") + draft.m_id + QStringLiteral(".png");

		PendingJob& captureJob = addJob(*session, JobKind::DraftCapture);
		captureJob.m_draftId = draft.m_id;
		captureJob.m_screenshotId = draft.m_capture.m_id;
		captureJob.m_destination = draft.m_capture.m_path;
		const QString captureJobId = captureJob.m_id;

		const QString repo = projectRepo(*session);
		const bool hasRepo = !repo.isEmpty();
		PendingJob& gitJob = addJob(*session, JobKind::Git);
		gitJob.m_draftId = draft.m_id;
		const QString gitJobId = gitJob.m_id;
		if (!hasRepo)
		{
			gitJob.m_status = QStringLiteral("failed");
			gitJob.m_error = QStringLiteral("No Git repository configured");
			draft.m_gitStatus = QStringLiteral("unavailable");
		}
		session->m_drafts.append(draft);
		save(*session);

		CaptureRequest request;
		request.m_jobId = captureJobId;
		request.m_sessionKey = session->key();
		request.m_project = session->m_project;
		request.m_screenshotId = draft.m_capture.m_id;
		request.m_relativePath = draft.m_capture.m_path;
		request.m_destination = m_store->absoluteMediaPath(*session, draft.m_capture.m_path);
		request.m_interactiveSelection = m_interactiveSelection;
		request.m_boundaryGeneration = projectBoundaryGeneration(session->m_project);
		const auto boundary = m_projects->boundary(session->m_project);
		if (boundary)
		{
			request.m_boundary = *boundary;
			request.m_hasBoundary = true;
		}
		emitCaptureRequest(request);
		if (hasRepo)
		{
			emitGitSnapshotRequest(gitJobId, repo);
		}

		if (m_activeRecording.m_active && !m_activeRecording.m_draftTake &&
			m_activeRecording.m_sessionKey == session->key())
		{
			Observation* suspended = session->observation(m_activeRecording.m_observationId);
			if (suspended && suspended->m_recordingStatus == QStringLiteral("recording"))
			{
				m_suspendedSessionKey = session->key();
				m_suspendedObservationId = suspended->m_id;
				m_suspendedExpectsRecording = true;
				BugDraft* storedDraft = session->draft(draft.m_id);
				if (storedDraft)
				{
					storedDraft->m_suspendedObservationId = suspended->m_id;
					storedDraft->m_resumeAfterClosing = true;
					save(*session);
				}
				stopActiveRecording(*session);
			}
		}
		emit draftUpdated(session->key(), draft.m_id);
		emit stateChanged();
		QJsonObject payload;
		payload.insert(QStringLiteral("draftId"), draft.m_id);
		payload.insert(QStringLiteral("jobId"), captureJobId);
		payload.insert(QStringLiteral("existing"), false);
		return CommandResult::success(command.m_requestId, payload);
	}

	CommandResult SessionController::dictateField(const Command& command)
	{
		int statusCode = 200;
		QString error;
		SessionState* session = requireActive(command.m_project, statusCode, error);
		if (!session)
		{
			return CommandResult::failure(statusCode, error, command.m_requestId);
		}
		BugDraft* draft = findOpenDraft(*session, command.m_draftId);
		if (!draft)
		{
			return CommandResult::failure(
				409, QStringLiteral("Open a bug draft first"), command.m_requestId
			);
		}
		const QStringList fields{
			QStringLiteral("title"),
			QStringLiteral("comments"),
			QStringLiteral("severity"),
			QStringLiteral("system"),
			QStringLiteral("steps"),
			QStringLiteral("expected"),
			QStringLiteral("actual")
		};
		if (!fields.contains(command.m_fieldId))
		{
			return CommandResult::failure(
				400, QStringLiteral("Unknown dictation field"), command.m_requestId
			);
		}
		if (m_activeRecording.m_active)
		{
			if (!m_activeRecording.m_draftTake || m_activeRecording.m_draftId != draft->m_id)
			{
				return CommandResult::failure(
					409, QStringLiteral("Another recording is active"), command.m_requestId
				);
			}
			for (const auto& take : draft->m_takes)
			{
				if (take.m_id == m_activeRecording.m_takeId &&
					take.m_status == QStringLiteral("stopping"))
				{
					return CommandResult::failure(
						409, QStringLiteral("Previous dictation is stopping"), command.m_requestId
					);
				}
			}
			stopDraftTake(*session, *draft);
			QJsonObject payload;
			payload.insert(QStringLiteral("recording"), false);
			payload.insert(QStringLiteral("draftId"), draft->m_id);
			payload.insert(QStringLiteral("takeId"), m_activeRecording.m_takeId);
			return CommandResult::success(command.m_requestId, payload);
		}
		const QString snapshot = draftFieldText(*draft, command.m_fieldId);
		const int position = qBound(
			0,
			command.m_insertionPosition < 0 ? snapshot.size() : command.m_insertionPosition,
			snapshot.size()
		);
		PendingJob& recordingJob = addJob(*session, JobKind::DraftRecording);
		recordingJob.m_draftId = draft->m_id;
		recordingJob.m_fieldId = command.m_fieldId;
		recordingJob.m_insertionPosition = position;
		const QString takeId = recordingJob.m_id;
		recordingJob.m_takeId = takeId;
		const int takeNumber = draft->m_takes.size() + 1;
		const QString audioPath = QStringLiteral("audio/") + draft->m_id +
			QStringLiteral("-take-") +
			QString::number(takeNumber, 10).rightJustified(3, QLatin1Char('0')) +
			QStringLiteral(".wav");
		recordingJob.m_destination = audioPath;
		recordingJob.m_audioPath = audioPath;
		TakeRecord take;
		take.m_id = takeId;
		take.m_draftId = draft->m_id;
		take.m_fieldId = command.m_fieldId;
		take.m_insertionPosition = position;
		take.m_fieldSnapshot = snapshot;
		take.m_audioPath = audioPath;
		take.m_createdAt = now();
		take.m_status = QStringLiteral("recording");
		draft->m_takes.append(take);
		save(*session);
		m_activeRecording.m_active = true;
		m_activeRecording.m_draftTake = true;
		m_activeRecording.m_sessionKey = session->key();
		m_activeRecording.m_observationId.clear();
		m_activeRecording.m_draftId = draft->m_id;
		m_activeRecording.m_takeId = takeId;
		m_activeRecording.m_jobId = takeId;
		RecordingStartRequest request;
		request.m_jobId = takeId;
		request.m_sessionKey = session->key();
		request.m_draftId = draft->m_id;
		request.m_takeId = takeId;
		request.m_relativePath = audioPath;
		request.m_destination = m_store->absoluteMediaPath(*session, audioPath);
		request.m_maxSeconds = m_projects->recording().m_maxSeconds;
		emitRecordingStartRequest(request);
		emit draftTakeUpdated(session->key(), draft->m_id, takeId);
		emit stateChanged();
		QJsonObject payload;
		payload.insert(QStringLiteral("recording"), true);
		payload.insert(QStringLiteral("draftId"), draft->m_id);
		payload.insert(QStringLiteral("takeId"), takeId);
		payload.insert(QStringLiteral("fieldId"), command.m_fieldId);
		return CommandResult::success(command.m_requestId, payload);
	}

	void SessionController::stopDraftTake(SessionState& session, BugDraft& draft)
	{
		if (!m_activeRecording.m_active || !m_activeRecording.m_draftTake ||
			m_activeRecording.m_draftId != draft.m_id)
		{
			return;
		}
		for (auto& take : draft.m_takes)
		{
			if (take.m_id == m_activeRecording.m_takeId)
			{
				if (take.m_status == QStringLiteral("stopping"))
				{
					return;
				}
				take.m_status = QStringLiteral("stopping");
				save(session);
				RecordingStopRequest request;
				request.m_jobId = m_activeRecording.m_jobId;
				request.m_sessionKey = session.key();
				request.m_draftId = draft.m_id;
				request.m_takeId = take.m_id;
				emit recordingStopRequested(request);
				emit draftTakeUpdated(session.key(), draft.m_id, take.m_id);
				notify(
					QStringLiteral("Dictation stopped; transcription will follow"),
					QStringLiteral("stop")
				);
				emit stateChanged();
				return;
			}
		}
	}

	CommandResult SessionController::stopFieldDictation(const Command& command)
	{
		int statusCode = 200;
		QString error;
		SessionState* session = requireActive(command.m_project, statusCode, error);
		if (!session)
		{
			return CommandResult::failure(statusCode, error, command.m_requestId);
		}
		BugDraft* draft = findOpenDraft(*session, command.m_draftId);
		if (!draft)
		{
			return CommandResult::failure(
				409, QStringLiteral("Open a bug draft first"), command.m_requestId
			);
		}
		if (m_activeRecording.m_active && m_activeRecording.m_draftTake &&
			m_activeRecording.m_draftId == draft->m_id)
		{
			stopDraftTake(*session, *draft);
		}
		QJsonObject payload;
		payload.insert(QStringLiteral("recording"), false);
		payload.insert(QStringLiteral("draftId"), draft->m_id);
		return CommandResult::success(command.m_requestId, payload);
	}

	CommandResult SessionController::saveBugDraft(const Command& command)
	{
		int statusCode = 200;
		QString error;
		SessionState* session = requireActive(command.m_project, statusCode, error);
		if (!session)
		{
			return CommandResult::failure(statusCode, error, command.m_requestId);
		}
		BugDraft* draft = findOpenDraft(*session, command.m_draftId);
		if (!draft)
		{
			return CommandResult::failure(
				409, QStringLiteral("No open bug draft"), command.m_requestId
			);
		}
		const QString draftId = draft->m_id;
		if (m_activeRecording.m_active && m_activeRecording.m_draftTake &&
			m_activeRecording.m_draftId == draftId)
		{
			stopDraftTake(*session, *draft);
		}
		QString saveError;
		if (!save(*session, &saveError))
		{
			emit stateChanged();
			return CommandResult::failure(
				500, QStringLiteral("Could not save bug draft: ") + saveError, command.m_requestId
			);
		}
		emit draftClosed(session->key(), draftId);
		resumeSuspendedNoteIfNeeded(*session, *draft);
		notify(QStringLiteral("Bug draft saved"), QStringLiteral("saved"));
		emit stateChanged();
		QJsonObject payload;
		payload.insert(QStringLiteral("draftId"), draftId);
		payload.insert(QStringLiteral("status"), QStringLiteral("draft"));
		return CommandResult::success(command.m_requestId, payload);
	}

	CommandResult SessionController::saveBug(const Command& command)
	{
		int statusCode = 200;
		QString error;
		SessionState* session = requireActive(command.m_project, statusCode, error);
		if (!session)
		{
			return CommandResult::failure(statusCode, error, command.m_requestId);
		}
		BugDraft* draft = findOpenDraft(*session, command.m_draftId);
		if (!draft)
		{
			return CommandResult::failure(
				409, QStringLiteral("No open bug draft"), command.m_requestId
			);
		}
		const QString draftId = draft->m_id;
		const bool suspended = !draft->m_suspendedObservationId.isEmpty();
		const bool resume = draft->m_resumeAfterClosing;
		if (m_activeRecording.m_active && m_activeRecording.m_draftTake &&
			m_activeRecording.m_draftId == draftId)
		{
			stopDraftTake(*session, *draft);
		}
		BugDraft copy = *draft;
		copy.m_resumeAfterClosing = resume;
		draft->m_status = QStringLiteral("saving");
		QString saveError;
		if (!save(*session, &saveError))
		{
			draft->m_status = QStringLiteral("open");
			emit stateChanged();
			return CommandResult::failure(
				500, QStringLiteral("Could not save bug draft: ") + saveError, command.m_requestId
			);
		}
		QString commitError;
		if (!maybeCommitSavingDraft(*session, *draft, &commitError))
		{
			emit stateChanged();
			return CommandResult::failure(
				500,
				QStringLiteral("Could not save bug: ") +
					(commitError.isEmpty() ? QStringLiteral("save failed") : commitError),
				command.m_requestId
			);
		}
		const bool stillSaving = session->draft(draftId) != nullptr;
		emit draftClosed(session->key(), draftId);
		if (suspended)
		{
			resumeSuspendedNoteIfNeeded(*session, copy);
		}
		emit stateChanged();
		QJsonObject payload;
		payload.insert(QStringLiteral("draftId"), draftId);
		payload.insert(
			QStringLiteral("status"),
			stillSaving ? QStringLiteral("saving") : QStringLiteral("saved")
		);
		return CommandResult::success(command.m_requestId, payload);
	}

	CommandResult SessionController::discardBugDraft(const Command& command)
	{
		int statusCode = 200;
		QString error;
		SessionState* session = requireActive(command.m_project, statusCode, error);
		if (!session)
		{
			return CommandResult::failure(statusCode, error, command.m_requestId);
		}
		BugDraft* draft = findOpenDraft(*session, command.m_draftId);
		if (!draft)
		{
			return CommandResult::failure(
				409, QStringLiteral("No open bug draft"), command.m_requestId
			);
		}
		const QString draftId = draft->m_id;
		BugDraft copy = *draft;
		const QString sessionKey = session->key();
		SessionState candidate = *session;
		for (auto& job : candidate.m_pendingJobs)
		{
			if (job.m_draftId == draftId && job.m_status != QStringLiteral("done") &&
				job.m_status != QStringLiteral("failed"))
			{
				job.m_status = QStringLiteral("failed");
				job.m_error = QStringLiteral("Draft discarded");
			}
		}
		for (int index = 0; index < candidate.m_drafts.size(); ++index)
		{
			if (candidate.m_drafts.at(index).m_id == draftId)
			{
				candidate.m_drafts.removeAt(index);
				break;
			}
		}
		QString saveError;
		if (!saveCandidate(candidate, &saveError))
		{
			emit stateChanged();
			return CommandResult::failure(
				500,
				QStringLiteral("Could not discard bug draft: ") + saveError,
				command.m_requestId
			);
		}
		*session = candidate;
		if (m_activeRecording.m_active && m_activeRecording.m_draftTake &&
			m_activeRecording.m_draftId == draftId)
		{
			RecordingStopRequest request;
			request.m_jobId = m_activeRecording.m_jobId;
			request.m_sessionKey = sessionKey;
			request.m_draftId = draftId;
			request.m_takeId = m_activeRecording.m_takeId;
			m_activeRecording = ActiveRecording{};
			emit recordingStopRequested(request);
		}
		cleanupDraftMedia(*session, copy);
		emit draftClosed(sessionKey, draftId);
		resumeSuspendedNoteIfNeeded(*session, copy);
		notify(QStringLiteral("Bug draft discarded"), QStringLiteral("info"));
		emit stateChanged();
		QJsonObject payload;
		payload.insert(QStringLiteral("draftId"), draftId);
		payload.insert(QStringLiteral("status"), QStringLiteral("discarded"));
		return CommandResult::success(command.m_requestId, payload);
	}

	CommandResult SessionController::retryDraftTakeCommand(const Command& command)
	{
		int statusCode = 200;
		QString error;
		SessionState* session = requireActive(command.m_project, statusCode, error);
		if (!session)
		{
			return CommandResult::failure(statusCode, error, command.m_requestId);
		}
		BugDraft* draft = findOpenDraft(*session, command.m_draftId);
		if (!draft)
		{
			return CommandResult::failure(
				409, QStringLiteral("No open bug draft"), command.m_requestId
			);
		}
		const QString requestedTake = command.m_text;
		const QString draftId = draft->m_id;
		SessionState candidate = *session;
		BugDraft* candidateDraft = candidate.draft(draftId);
		if (!candidateDraft)
		{
			return CommandResult::failure(
				409, QStringLiteral("No open bug draft"), command.m_requestId
			);
		}
		for (auto& take : candidateDraft->m_takes)
		{
			if (!requestedTake.isEmpty() && take.m_id != requestedTake)
			{
				continue;
			}
			if (take.m_status != QStringLiteral("failed") || !take.m_audioAvailable ||
				take.m_audioPath.isEmpty())
			{
				if (!requestedTake.isEmpty())
				{
					return CommandResult::failure(
						409,
						QStringLiteral("Only failed dictation with saved audio can be retried"),
						command.m_requestId
					);
				}
				continue;
			}
			take.m_status = QStringLiteral("queued");
			take.m_error.clear();
			PendingJob& job = addJob(candidate, JobKind::DraftTranscription);
			job.m_draftId = draftId;
			job.m_takeId = take.m_id;
			job.m_destination = take.m_audioPath;
			job.m_audioPath = take.m_audioPath;
			QString saveError;
			if (!saveCandidate(candidate, &saveError))
			{
				emit stateChanged();
				return CommandResult::failure(
					500,
					QStringLiteral("Could not queue dictation retry: ") + saveError,
					command.m_requestId
				);
			}
			*session = candidate;
			const QString takeId = take.m_id;
			const QString audioPath = take.m_audioPath;
			TranscriptionRequest request;
			request.m_jobId = job.m_id;
			request.m_sessionKey = session->key();
			request.m_draftId = draftId;
			request.m_takeId = takeId;
			request.m_audioPath = m_store->absoluteMediaPath(*session, audioPath);
			request.m_prompt = projectPrompt(*session);
			emitTranscriptionRequest(request);
			emit draftTakeUpdated(session->key(), draftId, takeId);
			emit stateChanged();
			QJsonObject payload;
			payload.insert(QStringLiteral("takeId"), takeId);
			payload.insert(QStringLiteral("status"), QStringLiteral("queued"));
			return CommandResult::success(command.m_requestId, payload);
		}
		return CommandResult::failure(
			409, QStringLiteral("No failed dictation take available"), command.m_requestId
		);
	}

	void SessionController::retryDraftTake(const QString& draftId, const QString& takeId)
	{
		Command command;
		command.m_type = CommandType::RetryDraftTake;
		command.m_draftId = draftId;
		command.m_text = takeId;
		execute(command);
	}

	void SessionController::updateDraftField(
		const QString& draftId, const QString& fieldId, const QString& text
	)
	{
		SessionState* session = m_store->activeSession();
		BugDraft* draft = session ? findOpenDraft(*session, draftId) : nullptr;
		if (!draft)
		{
			return;
		}
		setDraftFieldText(*draft, fieldId, text);
		save(*session);
		emit draftUpdated(session->key(), draftId);
	}

	void
	SessionController::updateDraftStrokes(const QString& draftId, const QVector<Stroke>& strokes)
	{
		SessionState* session = m_store->activeSession();
		BugDraft* draft = session ? findOpenDraft(*session, draftId) : nullptr;
		if (!draft)
		{
			return;
		}
		draft->m_capture.m_strokes = strokes;
		save(*session);
		emit draftUpdated(session->key(), draftId);
	}

	void SessionController::setDraftResumeAfterClosing(const QString& draftId, bool enabled)
	{
		SessionState* session = m_store->activeSession();
		BugDraft* draft = session ? findOpenDraft(*session, draftId) : nullptr;
		if (!draft)
		{
			return;
		}
		draft->m_resumeAfterClosing = enabled;
		draft->m_resumeDecided = true;
		save(*session);
		emit draftUpdated(session->key(), draftId);
	}

	bool SessionController::retryDraftCapture(const QString& draftId)
	{
		if (m_captureAreaSelectionActive)
		{
			return false;
		}
		SessionState* session = m_store->activeSession();
		BugDraft* draft = session ? findOpenDraft(*session, draftId) : nullptr;
		if (!draft || !session)
		{
			return false;
		}
		for (const auto& job : session->m_pendingJobs)
		{
			if (job.m_draftId == draftId && job.m_kind == JobKind::DraftCapture &&
				(job.m_status == QStringLiteral("pending") ||
				 job.m_status == QStringLiteral("running")))
			{
				return false;
			}
		}
		draft->m_capture.m_status = QStringLiteral("pending");
		draft->m_capture.m_error.clear();
		draft->m_capture.m_capturedAt = now();
		PendingJob& captureJob = addJob(*session, JobKind::DraftCapture);
		captureJob.m_draftId = draftId;
		captureJob.m_screenshotId = draft->m_capture.m_id;
		captureJob.m_destination = draft->m_capture.m_path;
		const QString captureJobId = captureJob.m_id;
		save(*session);
		CaptureRequest request;
		request.m_jobId = captureJobId;
		request.m_sessionKey = session->key();
		request.m_project = session->m_project;
		request.m_screenshotId = draft->m_capture.m_id;
		request.m_relativePath = draft->m_capture.m_path;
		request.m_destination = m_store->absoluteMediaPath(*session, draft->m_capture.m_path);
		request.m_interactiveSelection = m_interactiveSelection;
		request.m_boundaryGeneration = projectBoundaryGeneration(session->m_project);
		const auto boundary = m_projects->boundary(session->m_project);
		if (boundary)
		{
			request.m_boundary = *boundary;
			request.m_hasBoundary = true;
		}
		emit draftUpdated(session->key(), draftId);
		emitCaptureRequest(request);
		emit stateChanged();
		return true;
	}

	bool SessionController::reviewDraftTake(
		const QString& draftId, const QString& takeId, int insertionPosition
	)
	{
		SessionState* session = m_store->activeSession();
		BugDraft* draft = session ? findOpenDraft(*session, draftId) : nullptr;
		if (!draft)
		{
			return false;
		}
		for (auto& take : draft->m_takes)
		{
			if (take.m_id == takeId && take.m_needsReview && !take.m_transcript.isEmpty())
			{
				insertIntoDraftField(*draft, take.m_fieldId, insertionPosition, take.m_transcript);
				take.m_inserted = true;
				take.m_needsReview = false;
				save(*session);
				emit draftUpdated(session->key(), draftId);
				emit draftTakeUpdated(session->key(), draftId, takeId);
				return true;
			}
		}
		return false;
	}

	bool SessionController::updateObservationText(
		const QString& sessionKey,
		const QString& observationId,
		const QString& editedTranscript,
		const QString& comments,
		const QString& title
	)
	{
		SessionState* session = m_store->session(sessionKey);
		if (!session || !session->observation(observationId))
		{
			return false;
		}
		SessionState candidate = *session;
		Observation* observation = candidate.observation(observationId);
		observation->m_editedTranscript = editedTranscript;
		observation->m_hasEditedTranscript = editedTranscript != observation->m_transcript;
		observation->m_comments = comments;
		observation->m_title = title;
		if (!saveCandidate(candidate))
		{
			emit stateChanged();
			return false;
		}
		*session = candidate;
		emitObservationUpdated(*session, observationId);
		emit stateChanged();
		return true;
	}

	bool SessionController::saveExistingScreenshotEdit(
		const QString& sessionKey,
		const QString& observationId,
		const QString& screenshotId,
		const QVector<Stroke>& strokes,
		const QImage& renderedImage,
		QString* error
	)
	{
		SessionState* session = m_store->session(sessionKey);
		if (!session || !session->observation(observationId))
		{
			if (error)
			{
				*error = QStringLiteral("Screenshot is not available for editing");
			}
			return false;
		}
		SessionState candidate = *session;
		Observation* observation = candidate.observation(observationId);
		ScreenshotRecord* shot = nullptr;
		if (observation)
		{
			for (auto& entry : observation->m_screenshots)
			{
				if (entry.m_id == screenshotId)
				{
					shot = &entry;
					break;
				}
			}
		}
		if (!observation || !shot || renderedImage.isNull())
		{
			if (error)
			{
				*error = QStringLiteral("Screenshot is not available for editing");
			}
			return false;
		}
		const QString baseStem = editBaseStem(shot->m_path);
		const int revision = shot->m_revision + 1;
		const QString renderedRelative = revision == 1
			? baseStem + QStringLiteral(".marked.png")
			: baseStem + QStringLiteral(".marked-%1.png").arg(revision);
		const QString originalRelative = shot->m_originalPath.isEmpty()
			? baseStem + QStringLiteral(".original.png")
			: shot->m_originalPath;
		const QString strokesRelative = baseStem + QStringLiteral(".strokes.json");
		bool ok = true;
		if (shot->m_originalPath.isEmpty())
		{
			const QString currentAbsolute = m_store->absoluteMediaPath(candidate, shot->m_path);
			ok = copyFileSync(
				currentAbsolute, m_store->absoluteMediaPath(candidate, originalRelative), error
			);
		}
		if (ok)
		{
			ok = saveBytesSync(
				m_store->absoluteMediaPath(candidate, strokesRelative),
				strokesDocumentToJson(strokes),
				error
			);
		}
		if (ok)
		{
			ok = saveImageSync(
				m_store->absoluteMediaPath(candidate, renderedRelative), renderedImage, error
			);
		}
		if (!ok)
		{
			return false;
		}
		shot->m_originalPath = originalRelative;
		shot->m_strokesPath = strokesRelative;
		shot->m_path = renderedRelative;
		shot->m_revision = revision;
		shot->m_status = QStringLiteral("saved");
		shot->m_error.clear();
		shot->m_width = renderedImage.width();
		shot->m_height = renderedImage.height();
		QString saveError;
		if (!saveCandidate(candidate, &saveError))
		{
			if (error)
			{
				*error = saveError;
			}
			emit stateChanged();
			return false;
		}
		*session = candidate;
		emitObservationUpdated(*session, observationId);
		emit stateChanged();
		return true;
	}

	void SessionController::clearSuspendedNote()
	{
		m_suspendedSessionKey.clear();
		m_suspendedObservationId.clear();
	}

	void SessionController::resumeSuspendedNoteIfNeeded(
		const SessionState& session, const BugDraft& draft
	)
	{
		const ResumeContext context{
			m_suspendedSessionKey == session.key() &&
				m_suspendedObservationId == draft.m_suspendedObservationId &&
				m_store->activeSession() == &session && session.m_status == SessionStatus::Active,
			m_suspendedExpectsRecording && !m_activeRecording.m_active,
			false,
			!m_suspendedExpectsRecording && !m_suspendedObservationId.isEmpty(),
			session.m_status != SessionStatus::Active,
			false
		};
		const bool resume = draft.m_resumeAfterClosing &&
			!draft.m_suspendedObservationId.isEmpty() && BugPolicy::mayResumeNote(context);
		const QString observationId = draft.m_suspendedObservationId;
		clearSuspendedNote();
		m_suspendedExpectsRecording = false;
		if (!resume)
		{
			return;
		}
		SessionState* active = m_store->activeSession();
		Observation* observation = active ? active->observation(observationId) : nullptr;
		if (!observation || observation->m_recordingStatus == QStringLiteral("recording") ||
			observation->m_recordingStatus == QStringLiteral("stopping"))
		{
			return;
		}
		startNoteSegment(*active, *observation, true);
	}

	void SessionController::startNoteSegment(
		SessionState& session, Observation& observation, bool resumed
	)
	{
		QString audioPath = observation.m_audioPath;
		if (audioPath.isEmpty())
		{
			audioPath = QStringLiteral("audio/") + observation.m_id + QStringLiteral(".wav");
		}
		else
		{
			audioPath = QStringLiteral("audio/") + observation.m_id + QStringLiteral("-") +
				QString::number(observation.m_audioSegments.size() + 1, 10)
					.rightJustified(3, QLatin1Char('0')) +
				QStringLiteral(".wav");
		}
		PendingJob& recordingJob = addJob(session, JobKind::Recording);
		recordingJob.m_observationId = observation.m_id;
		recordingJob.m_destination = audioPath;
		recordingJob.m_audioPath = audioPath;
		const QString jobId = recordingJob.m_id;
		AudioSegment segment;
		segment.m_id = jobId;
		segment.m_path = audioPath;
		segment.m_startedAt = now();
		segment.m_status = QStringLiteral("recording");
		observation.m_audioSegments.append(segment);
		if (observation.m_audioPath.isEmpty())
		{
			observation.m_audioPath = audioPath;
		}
		observation.m_recordingStatus = QStringLiteral("recording");
		observation.m_recordingError.clear();
		if (observation.m_transcript.isEmpty())
		{
			observation.m_transcriptStatus = QStringLiteral("waiting");
		}
		save(session);
		m_activeRecording.m_active = true;
		m_activeRecording.m_draftTake = false;
		m_activeRecording.m_sessionKey = session.key();
		m_activeRecording.m_observationId = observation.m_id;
		m_activeRecording.m_draftId.clear();
		m_activeRecording.m_takeId.clear();
		m_activeRecording.m_jobId = jobId;
		RecordingStartRequest request;
		request.m_jobId = jobId;
		request.m_sessionKey = session.key();
		request.m_observationId = observation.m_id;
		request.m_relativePath = audioPath;
		request.m_destination = m_store->absoluteMediaPath(session, audioPath);
		request.m_maxSeconds = m_projects->recording().m_maxSeconds;
		emitRecordingStartRequest(request);
		emitObservationUpdated(session, observation.m_id);
		if (resumed)
		{
			notify(QStringLiteral("Resumed note ") + observation.m_id, QStringLiteral("start"));
		}
		emit stateChanged();
	}

	void SessionController::cleanupDraftMedia(const SessionState& session, const BugDraft& draft)
	{
		if (!draft.m_capture.m_path.isEmpty())
		{
			QFile::remove(m_store->absoluteMediaPath(session, draft.m_capture.m_path));
		}
		if (!draft.m_capture.m_originalPath.isEmpty())
		{
			QFile::remove(m_store->absoluteMediaPath(session, draft.m_capture.m_originalPath));
		}
		if (!draft.m_capture.m_strokesPath.isEmpty())
		{
			QFile::remove(m_store->absoluteMediaPath(session, draft.m_capture.m_strokesPath));
		}
		for (const auto& take : draft.m_takes)
		{
			if (!take.m_audioPath.isEmpty())
			{
				QFile::remove(m_store->absoluteMediaPath(session, take.m_audioPath));
			}
		}
	}

	bool
	SessionController::commitDraft(SessionState& session, const QString& draftId, QString* errorOut)
	{
		SessionState candidate = session;
		BugDraft* draft = candidate.draft(draftId);
		if (!draft)
		{
			if (errorOut)
			{
				*errorOut = QStringLiteral("Bug draft is not available");
			}
			return false;
		}
		Observation observation;
		observation.m_id = nextObservationId(candidate);
		observation.m_sequence = nextSequence(candidate);
		observation.m_kind = ObservationKind::Bug;
		observation.m_capturedAt = draft->m_createdAt;
		observation.m_structuredBug = true;
		observation.m_title = draft->m_title;
		observation.m_comments = draft->m_comments;
		observation.m_bugDetails = draft->m_details;
		observation.m_git = draft->m_git;
		observation.m_hasGit = draft->m_hasGit;
		observation.m_gitStatus = draft->m_gitStatus == QStringLiteral("saved")
			? QStringLiteral("saved")
			: draft->m_gitStatus == QStringLiteral("pending") ? QStringLiteral("pending")
															  : QStringLiteral("unavailable");
		observation.m_recordingStatus = QStringLiteral("none");
		observation.m_transcriptStatus = QStringLiteral("none");
		if (draft->m_capture.m_status == QStringLiteral("saved") &&
			!draft->m_capture.m_path.isEmpty())
		{
			ScreenshotRecord shot;
			shot.m_id = draft->m_capture.m_id;
			shot.m_kind = ObservationKind::Screenshot;
			shot.m_capturedAt = draft->m_capture.m_capturedAt;
			shot.m_status = QStringLiteral("saved");
			const QString draftAbsolute =
				m_store->absoluteMediaPath(candidate, draft->m_capture.m_path);
			QString error;
			if (draft->m_capture.m_strokes.isEmpty())
			{
				const QString finalRelative =
					QStringLiteral("screenshots/") + observation.m_id + QStringLiteral(".png");
				if (copyFileSync(
						draftAbsolute, m_store->absoluteMediaPath(candidate, finalRelative), &error
					))
				{
					shot.m_path = finalRelative;
					shot.m_width = draft->m_capture.m_width;
					shot.m_height = draft->m_capture.m_height;
				}
				else
				{
					shot.m_status = QStringLiteral("failed");
					shot.m_error = QStringLiteral("Could not save draft image: ") + error;
				}
			}
			else
			{
				const QString originalRelative = QStringLiteral("screenshots/") + observation.m_id +
					QStringLiteral(".original.png");
				const QString strokesRelative = QStringLiteral("screenshots/") + observation.m_id +
					QStringLiteral(".strokes.json");
				const QString markedRelative = QStringLiteral("screenshots/") + observation.m_id +
					QStringLiteral(".marked.png");
				bool ok = copyFileSync(
					draftAbsolute, m_store->absoluteMediaPath(candidate, originalRelative), &error
				);
				if (ok)
				{
					ok = saveBytesSync(
						m_store->absoluteMediaPath(candidate, strokesRelative),
						strokesDocumentToJson(draft->m_capture.m_strokes),
						&error
					);
				}
				if (ok)
				{
					const QImage original(draftAbsolute);
					const QImage rendered =
						StrokeRenderer::renderImage(original, draft->m_capture.m_strokes);
					ok = !rendered.isNull() &&
						saveImageSync(
							m_store->absoluteMediaPath(candidate, markedRelative), rendered, &error
						);
					if (ok)
					{
						shot.m_path = markedRelative;
						shot.m_originalPath = originalRelative;
						shot.m_strokesPath = strokesRelative;
						shot.m_revision = 1;
						shot.m_width = rendered.width();
						shot.m_height = rendered.height();
					}
				}
				if (!ok)
				{
					shot.m_status = QStringLiteral("failed");
					shot.m_error = QStringLiteral("Could not save draft drawing: ") + error;
				}
			}
			observation.m_screenshots.append(shot);
		}
		else if (draft->m_capture.m_status == QStringLiteral("failed"))
		{
			ScreenshotRecord shot;
			shot.m_id = draft->m_capture.m_id;
			shot.m_kind = ObservationKind::Screenshot;
			shot.m_capturedAt = draft->m_capture.m_capturedAt;
			shot.m_status = QStringLiteral("failed");
			shot.m_error = draft->m_capture.m_error.isEmpty() ? QStringLiteral("Capture failed")
															  : draft->m_capture.m_error;
			observation.m_screenshots.append(shot);
		}
		observation.m_takes = draft->m_takes;
		observation.m_audioAvailable = !draft->m_takes.isEmpty();
		for (auto& job : candidate.m_pendingJobs)
		{
			if (job.m_draftId != draftId)
			{
				continue;
			}
			if (job.m_kind == JobKind::Git &&
				(job.m_status == QStringLiteral("pending") ||
				 job.m_status == QStringLiteral("running")))
			{
				job.m_draftId.clear();
				job.m_observationId = observation.m_id;
				observation.m_gitStatus = QStringLiteral("pending");
				continue;
			}
			if (job.m_status == QStringLiteral("pending") ||
				job.m_status == QStringLiteral("running"))
			{
				job.m_status = QStringLiteral("failed");
				job.m_error = QStringLiteral("Bug draft closed before job completed");
			}
		}
		const QString capturePath = draft->m_capture.m_path;
		candidate.m_observations.append(observation);
		for (int index = 0; index < candidate.m_drafts.size(); ++index)
		{
			if (candidate.m_drafts.at(index).m_id == draftId)
			{
				candidate.m_drafts.removeAt(index);
				break;
			}
		}
		QString saveError;
		if (!m_store->saveState(candidate, &saveError))
		{
			reportSaveFailure(saveError);
			if (errorOut)
			{
				*errorOut = saveError;
			}
			if (BugDraft* live = session.draft(draftId))
			{
				if (live->m_status == QStringLiteral("saving"))
				{
					live->m_status = QStringLiteral("open");
				}
			}
			emit stateChanged();
			return false;
		}
		session = candidate;
		if (!capturePath.isEmpty())
		{
			QFile::remove(m_store->absoluteMediaPath(session, capturePath));
		}
		emit observationAdded(session.key(), observation.m_id);
		notify(
			QStringLiteral("Bug ") + observation.m_id + QStringLiteral(" saved"),
			QStringLiteral("saved")
		);
		maybeFinalize(session);
		emit stateChanged();
		return true;
	}

	bool SessionController::maybeCommitSavingDraft(
		SessionState& session, BugDraft& draft, QString* errorOut
	)
	{
		if (draft.m_status != QStringLiteral("saving") || draftHasPendingTakes(draft))
		{
			return true;
		}
		for (const auto& job : session.m_pendingJobs)
		{
			if (job.m_draftId == draft.m_id &&
				(job.m_kind == JobKind::DraftCapture || job.m_kind == JobKind::DraftRecording ||
				 job.m_kind == JobKind::DraftTranscription) &&
				(job.m_status == QStringLiteral("pending") ||
				 job.m_status == QStringLiteral("running")))
			{
				return true;
			}
		}
		const QString draftId = draft.m_id;
		return commitDraft(session, draftId, errorOut);
	}

	CommandResult SessionController::retryTranscription(const Command& command)
	{
		if (!ProjectStore::validId(command.m_project) || command.m_sessionId.isEmpty() ||
			command.m_observationId.isEmpty())
		{
			return CommandResult::failure(
				400,
				QStringLiteral("Project, sessionId and observationId required"),
				command.m_requestId
			);
		}
		const QString key = command.m_project + QLatin1Char('/') + command.m_sessionId;
		SessionState* session = m_store->session(key);
		Observation* observation =
			session ? session->observation(command.m_observationId) : nullptr;
		if (!observation || observation->m_recordingStatus != QStringLiteral("saved") ||
			observation->m_transcriptStatus != QStringLiteral("failed"))
		{
			return CommandResult::failure(
				409,
				QStringLiteral("Only failed transcriptions with saved audio can be retried"),
				command.m_requestId
			);
		}
		observation->m_transcriptStatus = QStringLiteral("queued");
		observation->m_transcriptError.clear();
		if (session->m_status == SessionStatus::Complete)
		{
			session->m_status = SessionStatus::Finalizing;
			session->m_completedAt.clear();
		}
		QString audioPath = observation->m_audioPath;
		QString segmentId;
		for (auto& segment : observation->m_audioSegments)
		{
			if (segment.m_transcriptStatus == QStringLiteral("failed") ||
				(segmentId.isEmpty() && segment.m_transcriptStatus != QStringLiteral("saved")))
			{
				segment.m_transcriptStatus = QStringLiteral("queued");
				segment.m_transcriptError.clear();
				segmentId = segment.m_id;
				audioPath = segment.m_path;
				if (segment.m_transcriptStatus == QStringLiteral("queued"))
				{
					break;
				}
			}
		}
		if (segmentId.isEmpty() && !observation->m_audioSegments.isEmpty())
		{
			segmentId = observation->m_audioSegments.constFirst().m_id;
			audioPath = observation->m_audioSegments.constFirst().m_path;
		}
		PendingJob& job = addJob(*session, JobKind::Transcription);
		job.m_observationId = observation->m_id;
		job.m_segmentId = segmentId;
		job.m_destination = audioPath;
		job.m_audioPath = audioPath;
		save(*session);
		TranscriptionRequest request;
		request.m_jobId = job.m_id;
		request.m_sessionKey = session->key();
		request.m_observationId = observation->m_id;
		request.m_audioPath = m_store->absoluteMediaPath(*session, audioPath);
		request.m_prompt = projectPrompt(*session);
		emitTranscriptionRequest(request);
		emit stateChanged();

		QJsonObject payload;
		payload.insert(QStringLiteral("id"), observation->m_id);
		payload.insert(QStringLiteral("status"), QStringLiteral("queued"));
		return CommandResult::success(command.m_requestId, payload);
	}

	CommandResult SessionController::implementLater(const Command& command) const
	{
		Q_UNUSED(command);
		return CommandResult::failure(
			501, QStringLiteral("This action is not available in this build"), command.m_requestId
		);
	}

	void SessionController::completeGit(const QString& jobId, const GitSnapshotResult& result)
	{
		clearOutstandingJob(jobId);
		PendingJob* job = nullptr;
		SessionState* session = findSessionContainingJob(m_store, jobId, &job);
		if (!session || !job || job->m_kind != JobKind::Git ||
			job->m_status == QStringLiteral("done") || job->m_status == QStringLiteral("failed"))
		{
			return;
		}
		const bool available = result.available();
		if (!job->m_draftId.isEmpty())
		{
			BugDraft* draft = session->draft(job->m_draftId);
			if (draft)
			{
				draft->m_hasGit = available;
				if (available)
				{
					draft->m_git = *result.m_snapshot;
				}
				draft->m_gitStatus =
					available ? QStringLiteral("saved") : QStringLiteral("unavailable");
				job->m_status = available ? QStringLiteral("done") : QStringLiteral("failed");
				job->m_error = available ? QString() : result.m_error;
				save(*session);
				emit draftUpdated(session->key(), draft->m_id);
				if (draft->m_status == QStringLiteral("saving"))
				{
					maybeCommitSavingDraft(*session, *draft);
				}
				emit stateChanged();
			}
			return;
		}
		if (job->m_observationId.isEmpty())
		{
			session->m_hasGit = available;
			if (available)
			{
				session->m_git = *result.m_snapshot;
			}
			session->m_gitStatus =
				available ? QStringLiteral("saved") : QStringLiteral("unavailable");
		}
		else if (Observation* observation = session->observation(job->m_observationId))
		{
			observation->m_hasGit = available;
			if (available)
			{
				observation->m_git = *result.m_snapshot;
			}
			observation->m_gitStatus =
				available ? QStringLiteral("saved") : QStringLiteral("unavailable");
			emitObservationUpdated(*session, observation->m_id);
		}
		job->m_status = available ? QStringLiteral("done") : QStringLiteral("failed");
		job->m_error = available ? QString() : result.m_error;
		save(*session);
		maybeFinalize(*session);
		emit stateChanged();
	}

	void SessionController::completeCapture(
		const QString& jobId, const QImage& image, const QString& error
	)
	{
		PendingJob* job = nullptr;
		SessionState* session = findSessionContainingJob(m_store, jobId, &job);
		if (!session || !job || job->m_status == QStringLiteral("done") ||
			job->m_status == QStringLiteral("failed"))
		{
			clearOutstandingJob(jobId);
			return;
		}
		if (job->m_kind == JobKind::DraftCapture)
		{
			BugDraft* draft = session->draft(job->m_draftId);
			if (!draft)
			{
				clearOutstandingJob(jobId);
				return;
			}
			if (!error.isEmpty() || image.isNull())
			{
				const QString message =
					error.isEmpty() ? QStringLiteral("Capture produced no image") : error;
				const QString draftId = draft->m_id;
				const bool saving = draft->m_status == QStringLiteral("saving");
				draft->m_capture.m_status = QStringLiteral("failed");
				draft->m_capture.m_error = message;
				job->m_status = QStringLiteral("failed");
				job->m_error = message;
				clearOutstandingJob(jobId);
				save(*session);
				emit draftUpdated(session->key(), draftId);
				if (saving)
				{
					if (BugDraft* savingDraft = session->draft(draftId))
					{
						maybeCommitSavingDraft(*session, *savingDraft);
					}
				}
				else
				{
					emit draftDialogRequested(session->key(), draftId);
				}
				emit stateChanged();
				return;
			}
			job->m_status = QStringLiteral("running");
			const QString sessionKey = session->key();
			const QString draftId = draft->m_id;
			const QString destination =
				m_store->absoluteMediaPath(*session, draft->m_capture.m_path);
			const int width = image.width();
			const int height = image.height();
			QPointer<SessionController> self(this);
			m_store->writeImageAsync(
				destination,
				image,
				[self, jobId, sessionKey, draftId, width, height](
					bool ok, const QString& writeError
				)
				{
					if (self)
					{
						self->finishDraftCapture(
							jobId, sessionKey, draftId, ok, writeError, width, height
						);
					}
				}
			);
			return;
		}
		if (job->m_kind != JobKind::Capture)
		{
			clearOutstandingJob(jobId);
			return;
		}
		if (job->m_editAfterCapture)
		{
			m_editDrafts.insert(jobId, image);
			job->m_status = QStringLiteral("running");
			emit imageEditRequested(jobId, image);
			return;
		}
		Observation* observation = session->observation(job->m_observationId);
		ScreenshotRecord* shot = nullptr;
		if (observation)
		{
			for (auto& candidate : observation->m_screenshots)
			{
				if (candidate.m_id == job->m_screenshotId)
				{
					shot = &candidate;
					break;
				}
			}
		}
		if (!observation || !shot)
		{
			clearOutstandingJob(jobId);
			return;
		}
		if (!error.isEmpty() || image.isNull())
		{
			const QString message =
				error.isEmpty() ? QStringLiteral("Capture produced no image") : error;
			shot->m_status = QStringLiteral("failed");
			shot->m_error = message;
			job->m_status = QStringLiteral("failed");
			job->m_error = message;
			clearOutstandingJob(jobId);
			save(*session);
			emitObservationUpdated(*session, observation->m_id);
			notify(
				QStringLiteral("Screenshot failed for ") + observation->m_id,
				QStringLiteral("error")
			);
			maybeFinalize(*session);
			emit stateChanged();
			return;
		}
		job->m_status = QStringLiteral("running");
		const QString sessionKey = session->key();
		const QString observationId = observation->m_id;
		const QString screenshotId = shot->m_id;
		const QString destination = m_store->absoluteMediaPath(*session, shot->m_path);
		const int width = image.width();
		const int height = image.height();
		QPointer<SessionController> self(this);
		m_store->writeImageAsync(
			destination,
			image,
			[self, jobId, sessionKey, observationId, screenshotId, width, height](
				bool ok, const QString& writeError
			)
			{
				if (!self)
				{
					return;
				}
				self->finishCapture(
					jobId, sessionKey, observationId, screenshotId, ok, writeError, width, height
				);
			}
		);
	}

	void SessionController::completeEditedCapture(
		const QString& jobId, const QVector<Stroke>& strokes, const QImage& renderedImage
	)
	{
		PendingJob* job = nullptr;
		SessionState* session = findSessionContainingJob(m_store, jobId, &job);
		if (!session || !job || job->m_kind != JobKind::Capture || !m_editDrafts.contains(jobId))
		{
			clearOutstandingJob(jobId);
			return;
		}
		Observation* observation = session->observation(job->m_observationId);
		ScreenshotRecord* shot = nullptr;
		if (observation)
		{
			for (auto& candidate : observation->m_screenshots)
			{
				if (candidate.m_id == job->m_screenshotId)
				{
					shot = &candidate;
					break;
				}
			}
		}
		if (!observation || !shot)
		{
			m_editDrafts.remove(jobId);
			clearOutstandingJob(jobId);
			return;
		}
		const QImage original = m_editDrafts.take(jobId);
		const QImage rendered = renderedImage.isNull() ? original : renderedImage;
		if (original.isNull() || rendered.isNull())
		{
			const QString key = session->key();
			const QString observationId = observation->m_id;
			const QString screenshotId = shot->m_id;
			finishEditedCapture(
				jobId,
				key,
				observationId,
				screenshotId,
				false,
				QStringLiteral("Edited image is empty"),
				{},
				{},
				{},
				0,
				0,
				0
			);
			return;
		}
		const QString baseStem = editBaseStem(shot->m_path);
		const int revision = shot->m_revision + 1;
		const QString renderedRelative = revision == 1
			? baseStem + QStringLiteral(".marked.png")
			: baseStem + QStringLiteral(".marked-%1.png").arg(revision);
		const bool writeOriginal = shot->m_originalPath.isEmpty();
		const QString originalRelative =
			writeOriginal ? baseStem + QStringLiteral(".original.png") : shot->m_originalPath;
		const QString strokesRelative = baseStem + QStringLiteral(".strokes.json");
		const QString originalAbsolute = m_store->absoluteMediaPath(*session, originalRelative);
		const QString strokesAbsolute = m_store->absoluteMediaPath(*session, strokesRelative);
		const QString renderedAbsolute = m_store->absoluteMediaPath(*session, renderedRelative);
		const QByteArray strokesBytes = strokesDocumentToJson(strokes);
		const QString sessionKey = session->key();
		const QString observationId = observation->m_id;
		const QString screenshotId = shot->m_id;
		const int width = rendered.width();
		const int height = rendered.height();
		QPointer<SessionController> self(this);
		const auto finish = [self,
							 jobId,
							 sessionKey,
							 observationId,
							 screenshotId,
							 originalRelative,
							 strokesRelative,
							 renderedRelative,
							 revision,
							 width,
							 height](bool ok, const QString& error)
		{
			if (self)
			{
				self->finishEditedCapture(
					jobId,
					sessionKey,
					observationId,
					screenshotId,
					ok,
					error,
					originalRelative,
					strokesRelative,
					renderedRelative,
					revision,
					width,
					height
				);
			}
		};
		const auto writeRendered = [self, finish, renderedAbsolute, rendered]()
		{
			if (!self)
			{
				return;
			}
			self->m_store->writeImageAsync(
				renderedAbsolute,
				rendered,
				[finish](bool ok, const QString& error)
				{
					finish(ok, error);
				}
			);
		};
		const auto writeSidecar = [self, finish, writeRendered, strokesAbsolute, strokesBytes]()
		{
			if (!self)
			{
				return;
			}
			self->m_store->writeBytesAsync(
				strokesAbsolute,
				strokesBytes,
				[finish, writeRendered](bool ok, const QString& error)
				{
					if (!ok)
					{
						finish(false, error);
						return;
					}
					writeRendered();
				}
			);
		};
		if (writeOriginal)
		{
			m_store->writeImageAsync(
				originalAbsolute,
				original,
				[finish, writeSidecar](bool ok, const QString& error)
				{
					if (!ok)
					{
						finish(false, error);
						return;
					}
					writeSidecar();
				}
			);
		}
		else
		{
			writeSidecar();
		}
	}

	void SessionController::finishEditedCapture(
		const QString& jobId,
		const QString& sessionKey,
		const QString& observationId,
		const QString& screenshotId,
		bool ok,
		const QString& error,
		const QString& originalPath,
		const QString& strokesPath,
		const QString& renderedPath,
		int revision,
		int width,
		int height
	)
	{
		clearOutstandingJob(jobId);
		SessionState* session = m_store->session(sessionKey);
		PendingJob* job = session ? session->job(jobId) : nullptr;
		Observation* observation = session ? session->observation(observationId) : nullptr;
		if (!session || !job || !observation || job->m_status == QStringLiteral("done") ||
			job->m_status == QStringLiteral("failed"))
		{
			return;
		}
		ScreenshotRecord* shot = nullptr;
		for (auto& candidate : observation->m_screenshots)
		{
			if (candidate.m_id == screenshotId)
			{
				shot = &candidate;
				break;
			}
		}
		if (!shot)
		{
			return;
		}
		if (ok)
		{
			shot->m_originalPath = originalPath;
			shot->m_strokesPath = strokesPath;
			shot->m_path = renderedPath;
			shot->m_revision = revision;
			shot->m_status = QStringLiteral("saved");
			shot->m_error.clear();
			shot->m_width = width;
			shot->m_height = height;
			job->m_status = QStringLiteral("done");
			job->m_error.clear();
		}
		else
		{
			const QString message = error.isEmpty() ? QStringLiteral("Image save failed")
													: QStringLiteral("Image save failed: ") + error;
			shot->m_status = QStringLiteral("failed");
			shot->m_error = message;
			job->m_status = QStringLiteral("failed");
			job->m_error = message;
		}
		const bool saved = save(*session);
		if (ok && saved)
		{
			notify(
				QStringLiteral("Screenshot saved for ") + observation->m_id, QStringLiteral("saved")
			);
		}
		else if (!ok)
		{
			notify(
				QStringLiteral("Screenshot failed for ") + observation->m_id,
				QStringLiteral("error")
			);
		}
		emitObservationUpdated(*session, observation->m_id);
		maybeFinalize(*session);
		emit stateChanged();
	}

	void SessionController::finishDraftCapture(
		const QString& jobId,
		const QString& sessionKey,
		const QString& draftId,
		bool ok,
		const QString& error,
		int width,
		int height
	)
	{
		clearOutstandingJob(jobId);
		SessionState* session = m_store->session(sessionKey);
		PendingJob* job = session ? session->job(jobId) : nullptr;
		if (!session || !job)
		{
			return;
		}
		BugDraft* draft = session->draft(draftId);
		if (!draft)
		{
			if (!job->m_destination.isEmpty())
			{
				QFile::remove(m_store->absoluteMediaPath(*session, job->m_destination));
			}
			return;
		}
		if (job->m_status == QStringLiteral("done") || job->m_status == QStringLiteral("failed"))
		{
			return;
		}
		const bool saving = draft->m_status == QStringLiteral("saving");
		if (ok)
		{
			draft->m_capture.m_status = QStringLiteral("saved");
			draft->m_capture.m_error.clear();
			draft->m_capture.m_width = width;
			draft->m_capture.m_height = height;
			job->m_status = QStringLiteral("done");
			job->m_error.clear();
		}
		else
		{
			draft->m_capture.m_status = QStringLiteral("failed");
			draft->m_capture.m_error = QStringLiteral("Could not save capture: ") + error;
			job->m_status = QStringLiteral("failed");
			job->m_error = draft->m_capture.m_error;
		}
		save(*session);
		emit draftUpdated(session->key(), draftId);
		if (saving)
		{
			if (BugDraft* savingDraft = session->draft(draftId))
			{
				maybeCommitSavingDraft(*session, *savingDraft);
			}
		}
		else
		{
			emit draftDialogRequested(session->key(), draftId);
		}
		emit stateChanged();
	}

	void SessionController::cancelCapture(const QString& jobId)
	{
		clearOutstandingJob(jobId);
		m_editDrafts.remove(jobId);
		PendingJob* job = nullptr;
		SessionState* session = findSessionContainingJob(m_store, jobId, &job);
		if (!session || !job || job->m_kind != JobKind::Capture ||
			job->m_status == QStringLiteral("done") || job->m_status == QStringLiteral("failed"))
		{
			return;
		}
		const QString observationId = job->m_observationId;
		const QString screenshotId = job->m_screenshotId;
		Observation* observation = session->observation(observationId);
		if (!observation)
		{
			job->m_status = QStringLiteral("failed");
			job->m_error = QStringLiteral("Capture cancelled");
			save(*session);
			maybeFinalize(*session);
			emit stateChanged();
			return;
		}
		for (int index = 0; index < observation->m_screenshots.size(); ++index)
		{
			if (observation->m_screenshots.at(index).m_id == screenshotId)
			{
				observation->m_screenshots.removeAt(index);
				break;
			}
		}
		job->m_status = QStringLiteral("failed");
		job->m_error = QStringLiteral("Capture cancelled");
		const bool standalone = observation->m_screenshots.isEmpty() &&
			(observation->m_kind == ObservationKind::Screenshot ||
			 observation->m_kind == ObservationKind::Bookmark) &&
			observation->m_recordingStatus == QStringLiteral("none") &&
			observation->m_transcriptStatus == QStringLiteral("none") &&
			!observation->m_structuredBug;
		bool stillReferenced = false;
		if (standalone)
		{
			for (const auto& otherJob : session->m_pendingJobs)
			{
				if (otherJob.m_id != jobId && otherJob.m_observationId == observationId &&
					otherJob.m_status != QStringLiteral("done") &&
					otherJob.m_status != QStringLiteral("failed"))
				{
					stillReferenced = true;
					break;
				}
			}
		}
		if (standalone && !stillReferenced)
		{
			for (int index = 0; index < session->m_observations.size(); ++index)
			{
				if (session->m_observations.at(index).m_id == observationId)
				{
					session->m_observations.removeAt(index);
					break;
				}
			}
		}
		else
		{
			emitObservationUpdated(*session, observationId);
		}
		save(*session);
		maybeFinalize(*session);
		emit stateChanged();
	}

	void SessionController::finishCapture(
		const QString& jobId,
		const QString& sessionKey,
		const QString& observationId,
		const QString& screenshotId,
		bool ok,
		const QString& error,
		int width,
		int height
	)
	{
		clearOutstandingJob(jobId);
		SessionState* session = m_store->session(sessionKey);
		PendingJob* job = session ? session->job(jobId) : nullptr;
		Observation* observation = session ? session->observation(observationId) : nullptr;
		if (!session || !job || !observation || job->m_status == QStringLiteral("done") ||
			job->m_status == QStringLiteral("failed"))
		{
			return;
		}
		ScreenshotRecord* shot = nullptr;
		for (auto& candidate : observation->m_screenshots)
		{
			if (candidate.m_id == screenshotId)
			{
				shot = &candidate;
				break;
			}
		}
		if (!shot)
		{
			return;
		}
		if (ok)
		{
			shot->m_status = QStringLiteral("saved");
			shot->m_width = width;
			shot->m_height = height;
			job->m_status = QStringLiteral("done");
			job->m_error.clear();
		}
		else
		{
			const QString message = error.isEmpty()
				? QStringLiteral("Image write failed")
				: QStringLiteral("Image write failed: ") + error;
			shot->m_status = QStringLiteral("failed");
			shot->m_error = message;
			job->m_status = QStringLiteral("failed");
			job->m_error = message;
		}
		const bool saved = save(*session);
		if (ok && saved)
		{
			notify(
				QStringLiteral("Screenshot saved for ") + observation->m_id, QStringLiteral("saved")
			);
		}
		else if (!ok)
		{
			notify(
				QStringLiteral("Screenshot failed for ") + observation->m_id,
				QStringLiteral("error")
			);
		}
		emitObservationUpdated(*session, observation->m_id);
		maybeFinalize(*session);
		emit stateChanged();
	}

	void SessionController::completeRecording(
		const QString& jobId, bool audioAvailable, const QString& error
	)
	{
		clearOutstandingJob(jobId);
		PendingJob* job = nullptr;
		SessionState* session = findSessionContainingJob(m_store, jobId, &job);
		if (!session || !job)
		{
			return;
		}
		if (job->m_kind == JobKind::DraftRecording)
		{
			const QString relativeAudio = job->m_destination;
			const QString absoluteAudio = relativeAudio.isEmpty()
				? QString()
				: m_store->absoluteMediaPath(*session, relativeAudio);
			const bool exists = !absoluteAudio.isEmpty() && fileLargerThan(absoluteAudio, 44);
			BugDraft* draft = session->draft(job->m_draftId);
			if (!draft)
			{
				if (!absoluteAudio.isEmpty())
				{
					QFile::remove(absoluteAudio);
				}
				if (m_activeRecording.m_active && m_activeRecording.m_jobId == jobId)
				{
					m_activeRecording = ActiveRecording{};
				}
				return;
			}
			if (job->m_status == QStringLiteral("done") ||
				job->m_status == QStringLiteral("failed"))
			{
				return;
			}
			TakeRecord* take = nullptr;
			for (auto& candidate : draft->m_takes)
			{
				if (candidate.m_id == job->m_takeId)
				{
					take = &candidate;
					break;
				}
			}
			if (!take)
			{
				return;
			}
			const bool wasActive = m_activeRecording.m_active && m_activeRecording.m_jobId == jobId;
			if (wasActive)
			{
				m_activeRecording = ActiveRecording{};
			}
			if (!error.isEmpty())
			{
				take->m_status = QStringLiteral("failed");
				take->m_error = error;
				take->m_audioAvailable = audioAvailable || exists;
				job->m_status = QStringLiteral("failed");
				job->m_error = error;
				const bool saving = draft->m_status == QStringLiteral("saving");
				save(*session);
				emit draftTakeUpdated(session->key(), draft->m_id, take->m_id);
				if (saving)
				{
					if (BugDraft* savingDraft = session->draft(draft->m_id))
					{
						maybeCommitSavingDraft(*session, *savingDraft);
					}
				}
				notify(QStringLiteral("Dictation failed: ") + error, QStringLiteral("error"));
				emit stateChanged();
				return;
			}
			take->m_status = QStringLiteral("queued");
			take->m_audioAvailable = true;
			take->m_error.clear();
			job->m_status = QStringLiteral("done");
			job->m_error.clear();
			PendingJob& transcriptionJob = addJob(*session, JobKind::DraftTranscription);
			transcriptionJob.m_draftId = draft->m_id;
			transcriptionJob.m_takeId = take->m_id;
			transcriptionJob.m_destination = relativeAudio;
			transcriptionJob.m_audioPath = relativeAudio;
			const QString transcriptionJobId = transcriptionJob.m_id;
			const QString draftId = draft->m_id;
			const QString takeId = take->m_id;
			const bool saving = draft->m_status == QStringLiteral("saving");
			save(*session);
			emit draftTakeUpdated(session->key(), draftId, takeId);
			TranscriptionRequest request;
			request.m_jobId = transcriptionJobId;
			request.m_sessionKey = session->key();
			request.m_draftId = draftId;
			request.m_takeId = takeId;
			request.m_audioPath = absoluteAudio;
			request.m_prompt = projectPrompt(*session);
			emitTranscriptionRequest(request);
			if (saving)
			{
				if (BugDraft* savingDraft = session->draft(draftId))
				{
					maybeCommitSavingDraft(*session, *savingDraft);
				}
			}
			emit stateChanged();
			return;
		}
		if (job->m_kind != JobKind::Recording || job->m_status == QStringLiteral("done") ||
			job->m_status == QStringLiteral("failed"))
		{
			return;
		}
		Observation* observation = session->observation(job->m_observationId);
		if (!observation)
		{
			return;
		}
		const QString relativeAudio =
			job->m_destination.isEmpty() ? observation->m_audioPath : job->m_destination;
		const QString absoluteAudio = m_store->absoluteMediaPath(*session, relativeAudio);
		const bool exists = fileLargerThan(absoluteAudio, 44);
		AudioSegment* segment = nullptr;
		for (auto& candidate : observation->m_audioSegments)
		{
			if (candidate.m_id == jobId)
			{
				segment = &candidate;
				break;
			}
		}
		const bool wasActive = m_activeRecording.m_active && m_activeRecording.m_jobId == jobId;
		if (!error.isEmpty())
		{
			observation->m_recordingStatus = QStringLiteral("failed");
			observation->m_recordingError = error;
			observation->m_transcriptStatus = QStringLiteral("none");
			observation->m_audioAvailable = audioAvailable || exists;
			if (segment)
			{
				segment->m_status = QStringLiteral("failed");
				segment->m_error = error;
				segment->m_available = audioAvailable || exists;
				segment->m_endedAt = now();
			}
			job->m_status = QStringLiteral("failed");
			job->m_error = error;
			if (m_suspendedSessionKey == session->key() &&
				m_suspendedObservationId == observation->m_id)
			{
				m_suspendedExpectsRecording = false;
				clearSuspendedNote();
			}
			if (wasActive)
			{
				m_activeRecording = ActiveRecording{};
			}
			save(*session);
			emitObservationUpdated(*session, observation->m_id);
			notify(QStringLiteral("Recording failed: ") + error, QStringLiteral("error"));
			maybeFinalize(*session);
			emit stateChanged();
			return;
		}

		observation->m_recordingStatus = QStringLiteral("saved");
		observation->m_audioAvailable = true;
		observation->m_transcriptStatus = QStringLiteral("queued");
		observation->m_transcriptError.clear();
		if (segment)
		{
			segment->m_status = QStringLiteral("saved");
			segment->m_available = true;
			segment->m_endedAt = now();
			segment->m_error.clear();
			segment->m_transcriptStatus = QStringLiteral("queued");
			segment->m_transcriptError.clear();
		}
		job->m_status = QStringLiteral("done");
		job->m_error.clear();
		if (wasActive)
		{
			m_activeRecording = ActiveRecording{};
		}
		PendingJob& transcriptionJob = addJob(*session, JobKind::Transcription);
		transcriptionJob.m_observationId = observation->m_id;
		transcriptionJob.m_segmentId = jobId;
		transcriptionJob.m_destination = relativeAudio;
		transcriptionJob.m_audioPath = relativeAudio;
		save(*session);
		emitObservationUpdated(*session, observation->m_id);
		TranscriptionRequest request;
		request.m_jobId = transcriptionJob.m_id;
		request.m_sessionKey = session->key();
		request.m_observationId = observation->m_id;
		request.m_audioPath = absoluteAudio;
		request.m_prompt = projectPrompt(*session);
		emitTranscriptionRequest(request);
		maybeFinalize(*session);
		emit stateChanged();
	}

	void SessionController::completeTranscription(
		const QString& jobId, const TranscriptResult& result, const QString& error
	)
	{
		clearOutstandingJob(jobId);
		PendingJob* job = nullptr;
		SessionState* session = findSessionContainingJob(m_store, jobId, &job);
		if (!session || !job || job->m_status == QStringLiteral("done") ||
			job->m_status == QStringLiteral("failed"))
		{
			return;
		}
		if (job->m_kind == JobKind::DraftTranscription)
		{
			BugDraft* draft = session->draft(job->m_draftId);
			if (!draft)
			{
				return;
			}
			TakeRecord* take = nullptr;
			for (auto& candidate : draft->m_takes)
			{
				if (candidate.m_id == job->m_takeId)
				{
					take = &candidate;
					break;
				}
			}
			if (!take)
			{
				return;
			}
			const QString draftId = draft->m_id;
			const QString takeId = take->m_id;
			const bool saving = draft->m_status == QStringLiteral("saving");
			if (!error.isEmpty())
			{
				take->m_status = QStringLiteral("failed");
				take->m_error = error;
				job->m_status = QStringLiteral("failed");
				job->m_error = error;
				save(*session);
				emit draftTakeUpdated(session->key(), draftId, takeId);
				if (saving)
				{
					if (BugDraft* savingDraft = session->draft(draftId))
					{
						maybeCommitSavingDraft(*session, *savingDraft);
					}
				}
				notify(QStringLiteral("Dictation failed: ") + error, QStringLiteral("error"));
				emit stateChanged();
				return;
			}
			take->m_status = QStringLiteral("saved");
			take->m_transcript = result.m_text;
			take->m_language = result.m_language;
			take->m_segments = result.m_segments;
			take->m_error.clear();
			job->m_status = QStringLiteral("done");
			job->m_error.clear();
			const QString current = draftFieldText(*draft, take->m_fieldId);
			bool inserted = false;
			if (current == take->m_fieldSnapshot)
			{
				insertIntoDraftField(
					*draft, take->m_fieldId, take->m_insertionPosition, result.m_text
				);
				take->m_inserted = true;
				take->m_needsReview = false;
				inserted = true;
			}
			else
			{
				take->m_needsReview = true;
				take->m_inserted = false;
			}
			const bool saved = save(*session);
			emit draftTakeUpdated(session->key(), draftId, takeId);
			emit draftUpdated(session->key(), draftId);
			if (saving)
			{
				if (BugDraft* savingDraft = session->draft(draftId))
				{
					maybeCommitSavingDraft(*session, *savingDraft);
				}
			}
			if (saved)
			{
				notify(
					inserted ? QStringLiteral("Dictation inserted")
							 : QStringLiteral(
								   "Dictation finished; review the transcript before inserting"
							   ),
					inserted ? QStringLiteral("saved") : QStringLiteral("info")
				);
			}
			emit stateChanged();
			return;
		}
		if (job->m_kind != JobKind::Transcription)
		{
			return;
		}
		Observation* observation = session->observation(job->m_observationId);
		if (!observation)
		{
			return;
		}
		AudioSegment* segment = nullptr;
		for (auto& candidate : observation->m_audioSegments)
		{
			if (candidate.m_id == job->m_segmentId)
			{
				segment = &candidate;
				break;
			}
		}
		if (!error.isEmpty())
		{
			if (segment)
			{
				segment->m_transcriptStatus = QStringLiteral("failed");
				segment->m_transcriptError = error;
			}
			observation->m_transcriptStatus = QStringLiteral("failed");
			observation->m_transcriptError = error;
			job->m_status = QStringLiteral("failed");
			job->m_error = error;
			notify(
				QStringLiteral("Transcription failed for ") + observation->m_id,
				QStringLiteral("error")
			);
		}
		else
		{
			if (segment)
			{
				segment->m_transcript = result.m_text;
				segment->m_transcriptStatus = QStringLiteral("saved");
				segment->m_transcriptError.clear();
			}
			QStringList texts;
			bool pending = false;
			bool failed = false;
			for (const auto& candidate : observation->m_audioSegments)
			{
				if (candidate.m_transcriptStatus == QStringLiteral("queued") ||
					candidate.m_transcriptStatus == QStringLiteral("transcribing"))
				{
					pending = true;
				}
				if (candidate.m_transcriptStatus == QStringLiteral("failed"))
				{
					failed = true;
				}
				if (!candidate.m_transcript.isEmpty())
				{
					texts.append(candidate.m_transcript);
				}
			}
			if (observation->m_audioSegments.isEmpty())
			{
				texts.append(result.m_text);
			}
			observation->m_transcript = texts.join(QLatin1Char('\n'));
			observation->m_language = result.m_language;
			if (observation->m_audioSegments.size() <= 1)
			{
				observation->m_segments = result.m_segments;
			}
			observation->m_transcriptStatus = pending ? QStringLiteral("queued")
				: failed							  ? QStringLiteral("failed")
													  : QStringLiteral("saved");
			observation->m_transcriptError.clear();
			job->m_status = QStringLiteral("done");
			job->m_error.clear();
		}
		const bool saved = save(*session);
		if (error.isEmpty() && saved)
		{
			notify(
				QStringLiteral("Observation ") + observation->m_id + QStringLiteral(" transcribed"),
				QStringLiteral("saved")
			);
		}
		emitObservationUpdated(*session, observation->m_id);
		maybeFinalize(*session);
		emit stateChanged();
	}

	void SessionController::resumePendingWork()
	{
		const auto& sessions = m_store->sessions();
		QStringList sessionKeys = sessions.keys();
		for (const QString& key : sessionKeys)
		{
			SessionState* session = m_store->session(key);
			if (!session)
			{
				continue;
			}
			bool changed = false;
			for (auto& observation : session->m_observations)
			{
				if (observation.m_transcriptStatus != QStringLiteral("queued"))
				{
					continue;
				}
				PendingJob* pendingJob = nullptr;
				for (auto& job : session->m_pendingJobs)
				{
					if (job.m_kind == JobKind::Transcription &&
						job.m_observationId == observation.m_id &&
						job.m_status == QStringLiteral("pending"))
					{
						pendingJob = &job;
						break;
					}
				}
				if (!pendingJob)
				{
					PendingJob& job = addJob(*session, JobKind::Transcription);
					job.m_observationId = observation.m_id;
					job.m_destination = observation.m_audioPath;
					job.m_audioPath = observation.m_audioPath;
					pendingJob = &job;
					changed = true;
				}
				TranscriptionRequest request;
				request.m_jobId = scopedJobId(*session, pendingJob->m_id);
				request.m_sessionKey = session->key();
				request.m_observationId = observation.m_id;
				request.m_audioPath = m_store->absoluteMediaPath(*session, pendingJob->m_audioPath);
				request.m_prompt = projectPrompt(*session);
				emitTranscriptionRequest(request);
			}
			if (changed)
			{
				save(*session);
			}
			QStringList savingDrafts;
			for (auto& draft : session->m_drafts)
			{
				for (auto& take : draft.m_takes)
				{
					if (take.m_status != QStringLiteral("queued"))
					{
						continue;
					}
					PendingJob* pendingTake = nullptr;
					for (auto& job : session->m_pendingJobs)
					{
						if (job.m_kind == JobKind::DraftTranscription &&
							job.m_draftId == draft.m_id && job.m_takeId == take.m_id &&
							job.m_status == QStringLiteral("pending"))
						{
							pendingTake = &job;
							break;
						}
					}
					if (!pendingTake)
					{
						PendingJob& job = addJob(*session, JobKind::DraftTranscription);
						job.m_draftId = draft.m_id;
						job.m_takeId = take.m_id;
						job.m_destination = take.m_audioPath;
						job.m_audioPath = take.m_audioPath;
						pendingTake = &job;
						changed = true;
					}
					TranscriptionRequest request;
					request.m_jobId = scopedJobId(*session, pendingTake->m_id);
					request.m_sessionKey = session->key();
					request.m_draftId = draft.m_id;
					request.m_takeId = take.m_id;
					request.m_audioPath =
						m_store->absoluteMediaPath(*session, pendingTake->m_audioPath);
					request.m_prompt = projectPrompt(*session);
					emitTranscriptionRequest(request);
				}
				if (draft.m_status == QStringLiteral("saving"))
				{
					savingDrafts.append(draft.m_id);
				}
			}
			if (changed)
			{
				save(*session);
			}
			for (const QString& draftId : savingDrafts)
			{
				if (BugDraft* draft = session->draft(draftId))
				{
					maybeCommitSavingDraft(*session, *draft);
				}
			}
			if (session->m_status == SessionStatus::Finalizing && !session->isBusy())
			{
				maybeFinalize(*session);
			}
		}
	}

	void SessionController::beginShutdown()
	{
		m_shuttingDown = true;
	}

	void SessionController::cancelShutdown()
	{
		m_shuttingDown = false;
	}

	bool SessionController::isShuttingDown() const
	{
		return m_shuttingDown;
	}

	bool SessionController::retrySavePending() const
	{
		return !m_finalizeRetryKeys.isEmpty();
	}

	bool SessionController::retrySave()
	{
		bool ok = true;
		const QStringList keys = m_finalizeRetryKeys.values();
		for (const QString& key : keys)
		{
			SessionState* session = m_store->session(key);
			if (!session)
			{
				m_finalizeRetryKeys.remove(key);
				continue;
			}
			if (session->m_status == SessionStatus::Finalizing)
			{
				QStringList draftIds;
				for (const auto& draft : session->m_drafts)
				{
					if (draft.m_status == QStringLiteral("saving") ||
						draft.m_status == QStringLiteral("open"))
					{
						draftIds.append(draft.m_id);
					}
				}
				bool draftsSaved = true;
				bool committedAny = false;
				for (const QString& draftId : draftIds)
				{
					BugDraft* draft = session->draft(draftId);
					if (!draft || draftHasPendingTakes(*draft))
					{
						continue;
					}
					bool pending = false;
					for (const auto& job : session->m_pendingJobs)
					{
						if (job.m_draftId == draftId &&
							(job.m_kind == JobKind::DraftCapture ||
							 job.m_kind == JobKind::DraftRecording ||
							 job.m_kind == JobKind::DraftTranscription) &&
							(job.m_status == QStringLiteral("pending") ||
							 job.m_status == QStringLiteral("running")))
						{
							pending = true;
							break;
						}
					}
					if (pending)
					{
						continue;
					}
					draft->m_status = QStringLiteral("saving");
					if (!commitDraft(*session, draftId))
					{
						draftsSaved = false;
						break;
					}
					committedAny = true;
					emit draftClosed(key, draftId);
				}
				if (!draftsSaved)
				{
					ok = false;
					continue;
				}
				if (!committedAny && !session->isBusy())
				{
					maybeFinalize(*session, true);
				}
				if (m_finalizeRetryKeys.contains(key))
				{
					ok = false;
				}
			}
			else if (session->m_status == SessionStatus::Complete)
			{
				m_finalizeRetryKeys.remove(key);
			}
			else if (!save(*session))
			{
				ok = false;
			}
		}
		if (!m_finalizeRetryKeys.isEmpty())
		{
			emit stateChanged();
		}
		return ok;
	}

	bool SessionController::shutdown(int timeoutMs)
	{
		m_shuttingDown = true;
		m_editDrafts.clear();
		if (m_store->activeSession())
		{
			Command command;
			command.m_type = CommandType::EndSession;
			endSession(command);
		}
		const bool drained = m_store->waitForWrites(timeoutMs);
		if (!drained)
		{
			emit errorOccurred(QStringLiteral("Pending writes did not finish before shutdown"));
			notify(
				QStringLiteral(
					"Pending writes did not finish; keep the app open and retry shutdown"
				),
				QStringLiteral("error")
			);
		}
		return drained && m_finalizeRetryKeys.isEmpty();
	}

	const SessionState* SessionController::activeSession() const
	{
		return m_store->activeSession();
	}

	const SessionState* SessionController::latestSession() const
	{
		return m_store->latestSession();
	}

	const SessionStore* SessionController::store() const
	{
		return m_store;
	}

	SessionStore* SessionController::store()
	{
		return m_store;
	}

	QJsonObject SessionController::describeSession(const SessionState& session) const
	{
		QJsonObject object;
		object.insert(QStringLiteral("project"), session.m_project);
		object.insert(QStringLiteral("id"), session.m_id);
		object.insert(QStringLiteral("label"), session.m_label);
		object.insert(QStringLiteral("startedAt"), session.m_startedAt);
		if (!session.m_endedAt.isEmpty())
		{
			object.insert(QStringLiteral("endedAt"), session.m_endedAt);
		}
		if (!session.m_completedAt.isEmpty())
		{
			object.insert(QStringLiteral("completedAt"), session.m_completedAt);
		}
		object.insert(QStringLiteral("status"), sessionStatusName(session.m_status));
		object.insert(
			QStringLiteral("report"),
			QDir(m_store->directoryFor(session)).filePath(QStringLiteral("REPORT.md"))
		);
		object.insert(QStringLiteral("observations"), session.m_observations.size());
		int pending = 0;
		int failures = 0;
		for (const auto& observation : session.m_observations)
		{
			if (observationBusy(observation))
			{
				++pending;
			}
			bool failed = observation.m_transcriptStatus == QStringLiteral("failed") ||
				observation.m_recordingStatus == QStringLiteral("failed") ||
				observation.m_recordingStatus == QStringLiteral("interrupted");
			for (const auto& shot : observation.m_screenshots)
			{
				if (shot.m_status == QStringLiteral("failed"))
				{
					failed = true;
				}
			}
			if (failed)
			{
				++failures;
			}
		}
		object.insert(QStringLiteral("pending"), pending);
		object.insert(QStringLiteral("failures"), failures);
		return object;
	}

	QJsonObject SessionController::describeFeedEntry(const Observation& observation) const
	{
		QJsonObject entry;
		entry.insert(QStringLiteral("id"), observation.m_id);
		entry.insert(QStringLiteral("kind"), observationKindName(observation.m_kind));
		entry.insert(QStringLiteral("time"), observation.m_capturedAt);
		const QString transcript = observation.m_hasEditedTranscript
			? observation.m_editedTranscript
			: observation.m_transcript;
		if (!transcript.isEmpty())
		{
			entry.insert(QStringLiteral("transcript"), transcript);
		}
		entry.insert(
			QStringLiteral("status"),
			observation.m_transcriptStatus == QStringLiteral("none")
				? observation.m_recordingStatus
				: observation.m_transcriptStatus
		);
		entry.insert(
			QStringLiteral("retryable"), observation.m_transcriptStatus == QStringLiteral("failed")
		);
		const QString error = !observation.m_recordingError.isEmpty()
			? observation.m_recordingError
			: observation.m_transcriptError;
		if (!error.isEmpty())
		{
			entry.insert(QStringLiteral("error"), error);
		}
		QJsonArray images;
		for (const auto& shot : observation.m_screenshots)
		{
			QJsonObject image;
			image.insert(QStringLiteral("kind"), observationKindName(shot.m_kind));
			image.insert(QStringLiteral("status"), shot.m_status);
			if (!shot.m_error.isEmpty())
			{
				image.insert(QStringLiteral("error"), shot.m_error);
			}
			images.append(image);
		}
		entry.insert(QStringLiteral("images"), images);
		return entry;
	}

	QJsonObject SessionController::statusJson() const
	{
		QJsonObject status;
		QJsonArray projects;
		for (const auto& project : m_projects->projects())
		{
			QJsonObject item;
			item.insert(QStringLiteral("id"), project.m_id);
			item.insert(QStringLiteral("label"), project.m_label);
			projects.append(item);
		}
		status.insert(QStringLiteral("projects"), projects);
		const SessionState* latest = m_store->latestSession();
		QJsonArray entries;
		if (latest)
		{
			for (const auto& observation : latest->m_observations)
			{
				entries.append(describeFeedEntry(observation));
			}
		}
		status.insert(QStringLiteral("entries"), entries);
		const SessionState* active = m_store->activeSession();
		status.insert(
			QStringLiteral("active"),
			active ? QJsonValue(describeSession(*active)) : QJsonValue(QJsonValue::Null)
		);
		status.insert(
			QStringLiteral("latest"),
			latest ? QJsonValue(describeSession(*latest)) : QJsonValue(QJsonValue::Null)
		);
		if (m_activeRecording.m_active)
		{
			QJsonObject recording;
			recording.insert(QStringLiteral("id"), m_activeRecording.m_observationId);
			QString state = QStringLiteral("recording");
			const SessionState* owner = m_store->session(m_activeRecording.m_sessionKey);
			const Observation* observation =
				owner ? owner->observation(m_activeRecording.m_observationId) : nullptr;
			if (observation)
			{
				state = observation->m_recordingStatus;
			}
			recording.insert(QStringLiteral("state"), state);
			status.insert(QStringLiteral("recording"), recording);
		}
		else
		{
			status.insert(QStringLiteral("recording"), QJsonValue(QJsonValue::Null));
		}
		int pending = 0;
		const auto& sessions = m_store->sessions();
		for (auto it = sessions.constBegin(); it != sessions.constEnd(); ++it)
		{
			for (const auto& observation : it.value().m_observations)
			{
				if (observationBusy(observation))
				{
					++pending;
				}
			}
		}
		status.insert(QStringLiteral("pending"), pending);
		return status;
	}
} // namespace deck
