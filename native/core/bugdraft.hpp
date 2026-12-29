#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>

#include "observation.hpp"
#include "stroke.hpp"

namespace deck
{
	struct DraftCapture
	{
		QString m_id;
		QString m_capturedAt;
		QString m_status = QStringLiteral("pending");
		QString m_path;
		QString m_originalPath;
		QString m_strokesPath;
		QString m_error;
		int m_width = 0;
		int m_height = 0;
		QVector<Stroke> m_strokes;
		QJsonObject toJson() const;
		static DraftCapture fromJson(const QJsonObject& object);
	};

	struct BugDraft
	{
		QString m_id;
		qint64 m_sequence = 0;
		QString m_status = QStringLiteral("open");
		QString m_createdAt;
		GitSnapshot m_git;
		bool m_hasGit = false;
		QString m_gitStatus = QStringLiteral("pending");
		DraftCapture m_capture;
		QString m_title;
		QString m_comments;
		BugDetails m_details;
		QVector<TakeRecord> m_takes;
		QString m_suspendedObservationId;
		bool m_resumeAfterClosing = false;
		bool m_resumeDecided = false;

		QJsonObject toJson() const;
		static BugDraft fromJson(const QJsonObject& object);
	};

	struct ResumeContext
	{
		bool m_sameActiveSession = false;
		bool m_userExpectsRecording = false;
		bool m_explicitStop = false;
		bool m_deviceLost = false;
		bool m_sessionEnded = false;
		bool m_restarted = false;
	};

	class BugPolicy
	{
	public:
		static bool shouldSuspendNote(bool noteRecording, bool noteStopping);
		static bool mayResumeNote(const ResumeContext& context);
		static bool shouldOfferResume(const ResumeContext& context);
	};
} // namespace deck
