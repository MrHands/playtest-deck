#pragma once

#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QSet>
#include <QString>
#include <functional>
#include <optional>

#include "../storage/projectstore.hpp"
#include "../storage/sessionstore.hpp"
#include "command.hpp"
#include "sessionstate.hpp"
#include "stroke.hpp"

namespace deck
{
	struct CaptureRequest
	{
		QString m_jobId;
		QString m_sessionKey;
		QString m_project;
		QString m_observationId;
		QString m_screenshotId;
		QString m_relativePath;
		QString m_destination;
		CaptureBoundaryConfig m_boundary;
		bool m_hasBoundary = false;
		bool m_interactiveSelection = false;
		quint64 m_boundaryGeneration = 0;
	};

	enum class ProjectAction
	{
		EditMetadata,
		SetBoundary,
		ClearBoundary,
		RemoveProject
	};

	QString projectActionName(ProjectAction action);

	struct ProjectConflict
	{
		QString m_action;
		QString m_project;
		bool m_blocked = false;
		QString m_reason;
		QString m_sessionKey;
		QString m_sessionId;
		QString m_jobId;
		QString m_jobKind;
		QString m_jobStatus;
		QString m_observationId;
		bool m_orphaned = false;

		QJsonObject toJson() const;
	};

	struct RecordingStartRequest
	{
		QString m_jobId;
		QString m_sessionKey;
		QString m_observationId;
		QString m_draftId;
		QString m_takeId;
		QString m_relativePath;
		QString m_destination;
		int m_maxSeconds = 600;
	};

	struct RecordingStopRequest
	{
		QString m_jobId;
		QString m_sessionKey;
		QString m_observationId;
		QString m_draftId;
		QString m_takeId;
	};

	struct TranscriptionRequest
	{
		QString m_jobId;
		QString m_sessionKey;
		QString m_observationId;
		QString m_draftId;
		QString m_takeId;
		QString m_audioPath;
		QString m_prompt;
	};

	class SessionController : public QObject
	{
		Q_OBJECT
	public:
		explicit SessionController(
			ProjectStore* projects, SessionStore* store, QObject* parent = nullptr
		);

		void setClock(std::function<QDateTime()> utcNow, std::function<QString()> localDay);
		void setInteractiveCaptureSelection(bool enabled);
		QString utcNowIso() const;
		QString localDay() const;

		CommandResult execute(const Command& command);
		CommandResult createProject(const ProjectConfig& project);
		CommandResult updateProject(const ProjectConfig& project);
		CommandResult updateProject(const ProjectConfig& project, bool clearBoundary);
		CommandResult removeProject(const QString& id);
		CommandResult importLegacyConfiguration(const QString& legacyFile);
		ProjectConflict projectConflict(const QString& projectId, ProjectAction action) const;
		QJsonArray projectActivity() const;
		bool setProjectBoundary(
			const QString& projectId,
			const CaptureBoundaryConfig& boundary,
			std::optional<quint64> expectedGeneration = std::nullopt,
			QString* error = nullptr
		);
		bool clearProjectBoundary(const QString& projectId, QString* error = nullptr);
		quint64 projectBoundaryGeneration(const QString& projectId) const;
		void setCaptureAreaSelectionActive(bool active, const QString& projectId = QString());
		bool isCaptureAreaSelectionActive() const;
		void setProjectDialogOpen(bool open);
		bool isProjectDialogOpen() const;
		void resumePendingWork();
		void beginShutdown();
		void cancelShutdown();
		bool isShuttingDown() const;
		bool shutdown(int timeoutMs = 15000);
		bool retrySavePending() const;
		bool retrySave();

		void completeGit(const QString& jobId, const GitSnapshotResult& result);
		void completeCapture(const QString& jobId, const QImage& image, const QString& error);
		void completeEditedCapture(
			const QString& jobId, const QVector<Stroke>& strokes, const QImage& renderedImage
		);
		void cancelCapture(const QString& jobId);
		void completeRecording(const QString& jobId, bool audioAvailable, const QString& error);
		void completeTranscription(
			const QString& jobId, const TranscriptResult& result, const QString& error
		);

		QJsonObject statusJson() const;
		QJsonObject describeSession(const SessionState& session) const;
		const SessionState* activeSession() const;
		const SessionState* latestSession() const;
		const SessionStore* store() const;
		SessionStore* store();
		QString openDraftId() const;
		void updateDraftField(const QString& draftId, const QString& fieldId, const QString& text);
		void updateDraftStrokes(const QString& draftId, const QVector<Stroke>& strokes);
		void setDraftResumeAfterClosing(const QString& draftId, bool enabled);
		bool retryDraftCapture(const QString& draftId);
		void retryDraftTake(const QString& draftId, const QString& takeId);
		bool reviewDraftTake(const QString& draftId, const QString& takeId, int insertionPosition);
		bool updateObservationText(
			const QString& sessionKey,
			const QString& observationId,
			const QString& editedTranscript,
			const QString& comments,
			const QString& title
		);
		bool saveExistingScreenshotEdit(
			const QString& sessionKey,
			const QString& observationId,
			const QString& screenshotId,
			const QVector<Stroke>& strokes,
			const QImage& renderedImage,
			QString* error = nullptr
		);

	signals:
		void gitSnapshotRequested(const QString& jobId, const QString& repo);
		void captureRequested(const deck::CaptureRequest& request);
		void recordingStartRequested(const deck::RecordingStartRequest& request);
		void recordingStopRequested(const deck::RecordingStopRequest& request);
		void transcriptionRequested(const deck::TranscriptionRequest& request);
		void visibilityRequested(bool show);
		void stateChanged();
		void activeSessionChanged();
		void projectsChanged();
		void observationAdded(const QString& sessionKey, const QString& observationId);
		void observationUpdated(const QString& sessionKey, const QString& observationId);
		void draftDialogRequested(const QString& sessionKey, const QString& draftId);
		void draftClosed(const QString& sessionKey, const QString& draftId);
		void draftUpdated(const QString& sessionKey, const QString& draftId);
		void
		draftTakeUpdated(const QString& sessionKey, const QString& draftId, const QString& takeId);
		void imageEditRequested(const QString& jobId, const QImage& originalImage);
		void notification(const QString& text, const QString& kind);
		void errorOccurred(const QString& message);

	private:
		struct ActiveRecording
		{
			bool m_active = false;
			bool m_draftTake = false;
			QString m_sessionKey;
			QString m_observationId;
			QString m_draftId;
			QString m_takeId;
			QString m_jobId;
		};

		SessionState* requireActive(const QString& project, int& statusCode, QString& error);
		QString now() const;
		QString nextObservationId(SessionState& session);
		QString nextMediaId(SessionState& session);
		QString nextDraftId(SessionState& session);
		QString nextJobId(SessionState& session);
		qint64 nextSequence(SessionState& session);
		PendingJob& addJob(SessionState& session, JobKind kind);
		bool save(SessionState& session, QString* errorOut = nullptr);
		bool saveCandidate(const SessionState& candidate, QString* errorOut = nullptr);
		void reportSaveFailure(const QString& error);
		void maybeFinalize(SessionState& session, bool manualRetry = false);
		void notify(const QString& text, const QString& kind);
		void emitObservationUpdated(const SessionState& session, const QString& observationId);
		void stopActiveRecording(SessionState& session);
		void finishCapture(
			const QString& jobId,
			const QString& sessionKey,
			const QString& observationId,
			const QString& screenshotId,
			bool ok,
			const QString& error,
			int width,
			int height
		);
		void finishDraftCapture(
			const QString& jobId,
			const QString& sessionKey,
			const QString& draftId,
			bool ok,
			const QString& error,
			int width,
			int height
		);
		void finishEditedCapture(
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
		);
		QString projectPrompt(const SessionState& session) const;
		QString projectRepo(const SessionState& session) const;
		QJsonObject describeFeedEntry(const Observation& observation) const;
		bool jobIsLive(const SessionState& session, const PendingJob& job) const;
		QString jobActivityState(const SessionState& session, const PendingJob& job) const;
		QString conflictJobKind(const PendingJob& job) const;
		bool setBoundaryInternal(
			const QString& projectId,
			const CaptureBoundaryConfig* boundary,
			std::optional<quint64> expectedGeneration,
			QString* error
		);
		void markJobOutstanding(const QString& jobId);
		void clearOutstandingJob(const QString& jobId);
		void emitGitSnapshotRequest(const QString& jobId, const QString& repo);
		void emitCaptureRequest(const CaptureRequest& request);
		void emitRecordingStartRequest(const RecordingStartRequest& request);
		void emitTranscriptionRequest(const TranscriptionRequest& request);

		CommandResult startSession(const Command& command);
		CommandResult endSession(const Command& command);
		CommandResult toggleNote(const Command& command);
		CommandResult captureScreenshot(const Command& command);
		CommandResult retryTranscription(const Command& command);
		CommandResult reportBug(const Command& command);
		CommandResult dictateField(const Command& command);
		CommandResult stopFieldDictation(const Command& command);
		CommandResult saveBugDraft(const Command& command);
		CommandResult saveBug(const Command& command);
		CommandResult discardBugDraft(const Command& command);
		CommandResult retryDraftTakeCommand(const Command& command);
		CommandResult implementLater(const Command& command) const;
		BugDraft* findOpenDraft(SessionState& session, const QString& draftId = {});
		const BugDraft*
		findOpenDraft(const SessionState& session, const QString& draftId = {}) const;
		void startNoteSegment(SessionState& session, Observation& observation, bool resumed);
		void stopDraftTake(SessionState& session, BugDraft& draft);
		bool
		maybeCommitSavingDraft(SessionState& session, BugDraft& draft, QString* errorOut = nullptr);
		bool
		commitDraft(SessionState& session, const QString& draftId, QString* errorOut = nullptr);
		void cleanupDraftMedia(const SessionState& session, const BugDraft& draft);
		bool draftHasPendingTakes(const BugDraft& draft) const;
		QString draftFieldText(const BugDraft& draft, const QString& fieldId) const;
		void setDraftFieldText(BugDraft& draft, const QString& fieldId, const QString& text);
		void insertIntoDraftField(
			BugDraft& draft, const QString& fieldId, int position, const QString& text
		);
		void resumeSuspendedNoteIfNeeded(const SessionState& session, const BugDraft& draft);
		void clearSuspendedNote();

		ProjectStore* m_projects;
		SessionStore* m_store;
		std::function<QDateTime()> m_utcClock;
		std::function<QString()> m_localDay;
		QMap<QString, CommandResult> m_results;
		QHash<QString, QImage> m_editDrafts;
		ActiveRecording m_activeRecording;
		QString m_suspendedSessionKey;
		QString m_suspendedObservationId;
		bool m_suspendedExpectsRecording = false;
		bool m_interactiveSelection = false;
		bool m_shuttingDown = false;
		bool m_projectDialogOpen = false;
		bool m_captureAreaSelectionActive = false;
		QString m_captureAreaProject;
		QSet<QString> m_finalizeRetryKeys;
		QSet<QString> m_outstandingJobs;
		QHash<QString, quint64> m_boundaryGenerations;
		quint64 m_nextBoundaryGeneration = 1;
	};
} // namespace deck

Q_DECLARE_METATYPE(deck::CaptureRequest)
Q_DECLARE_METATYPE(deck::RecordingStartRequest)
Q_DECLARE_METATYPE(deck::RecordingStopRequest)
Q_DECLARE_METATYPE(deck::TranscriptionRequest)
