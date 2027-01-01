#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>

#include "bugdraft.hpp"
#include "observation.hpp"
#include "pendingjob.hpp"

namespace deck
{
	enum class SessionStatus
	{
		Active,
		Finalizing,
		Complete
	};

	QString sessionStatusName(SessionStatus status);
	SessionStatus sessionStatusFromName(const QString& name);

	struct SessionState
	{
		int m_schema = 3;
		QString m_project;
		QString m_id;
		QString m_label;
		QString m_projectPrompt;
		bool m_hasProjectPrompt = false;
		QString m_projectRepo;
		bool m_hasProjectRepo = false;
		QString m_startedAt;
		QString m_endedAt;
		QString m_completedAt;
		SessionStatus m_status = SessionStatus::Active;
		QVector<Observation> m_observations;
		QVector<BugDraft> m_drafts;
		QVector<PendingJob> m_pendingJobs;
		GitSnapshot m_git;
		bool m_hasGit = false;
		QString m_gitStatus = QStringLiteral("pending");
		qint64 m_nextSequence = 1;
		int m_nextObservationNumber = 1;
		int m_nextMediaNumber = 1;
		int m_nextJobNumber = 1;
		int m_nextDraftNumber = 1;

		QString key() const
		{
			return m_project + QLatin1Char('/') + m_id;
		}
		Observation* observation(const QString& observationId);
		const Observation* observation(const QString& observationId) const;
		BugDraft* draft(const QString& draftId);
		const BugDraft* draft(const QString& draftId) const;
		PendingJob* job(const QString& jobId);
		const PendingJob* job(const QString& jobId) const;
		bool isBusy() const;
		QJsonObject toJson() const;
		static SessionState fromJson(const QJsonObject& object);
	};
} // namespace deck
