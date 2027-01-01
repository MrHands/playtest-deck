#include <QJsonArray>
#include <QJsonValue>

#include "sessionstate.hpp"

namespace deck
{
	QString sessionStatusName(SessionStatus status)
	{
		switch (status)
		{
		case SessionStatus::Active:
			return QStringLiteral("active");
		case SessionStatus::Finalizing:
			return QStringLiteral("finalizing");
		case SessionStatus::Complete:
			return QStringLiteral("complete");
		}
		return QStringLiteral("active");
	}

	SessionStatus sessionStatusFromName(const QString& name)
	{
		if (name == QStringLiteral("complete"))
		{
			return SessionStatus::Complete;
		}
		if (name == QStringLiteral("finalizing"))
		{
			return SessionStatus::Finalizing;
		}
		return SessionStatus::Active;
	}

	Observation* SessionState::observation(const QString& observationId)
	{
		for (auto& item : m_observations)
		{
			if (item.m_id == observationId)
			{
				return &item;
			}
		}
		return nullptr;
	}

	const Observation* SessionState::observation(const QString& observationId) const
	{
		for (const auto& item : m_observations)
		{
			if (item.m_id == observationId)
			{
				return &item;
			}
		}
		return nullptr;
	}

	BugDraft* SessionState::draft(const QString& draftId)
	{
		for (auto& item : m_drafts)
		{
			if (item.m_id == draftId)
			{
				return &item;
			}
		}
		return nullptr;
	}

	const BugDraft* SessionState::draft(const QString& draftId) const
	{
		for (const auto& item : m_drafts)
		{
			if (item.m_id == draftId)
			{
				return &item;
			}
		}
		return nullptr;
	}

	PendingJob* SessionState::job(const QString& jobId)
	{
		for (auto& item : m_pendingJobs)
		{
			if (item.m_id == jobId)
			{
				return &item;
			}
		}
		return nullptr;
	}

	const PendingJob* SessionState::job(const QString& jobId) const
	{
		for (const auto& item : m_pendingJobs)
		{
			if (item.m_id == jobId)
			{
				return &item;
			}
		}
		return nullptr;
	}

	bool SessionState::isBusy() const
	{
		for (const auto& item : m_observations)
		{
			if (observationBusy(item))
			{
				return true;
			}
		}
		for (const auto& item : m_drafts)
		{
			if (item.m_status == QStringLiteral("open") ||
				item.m_status == QStringLiteral("saving"))
			{
				return true;
			}
			if (item.m_capture.m_status == QStringLiteral("pending"))
			{
				return true;
			}
			if (item.m_gitStatus == QStringLiteral("pending"))
			{
				return true;
			}
			for (const auto& take : item.m_takes)
			{
				if (take.m_status == QStringLiteral("recording") ||
					take.m_status == QStringLiteral("stopping") ||
					take.m_status == QStringLiteral("queued") ||
					take.m_status == QStringLiteral("transcribing"))
				{
					return true;
				}
			}
		}
		return false;
	}

	QJsonObject SessionState::toJson() const
	{
		QJsonObject object;
		object.insert(QStringLiteral("schema"), m_schema);
		object.insert(QStringLiteral("project"), m_project);
		object.insert(QStringLiteral("id"), m_id);
		object.insert(QStringLiteral("label"), m_label);
		if (m_hasProjectPrompt)
		{
			object.insert(QStringLiteral("projectPrompt"), m_projectPrompt);
		}
		if (m_hasProjectRepo)
		{
			object.insert(QStringLiteral("projectRepo"), m_projectRepo);
		}
		object.insert(QStringLiteral("startedAt"), m_startedAt);
		if (!m_endedAt.isEmpty())
		{
			object.insert(QStringLiteral("endedAt"), m_endedAt);
		}
		if (!m_completedAt.isEmpty())
		{
			object.insert(QStringLiteral("completedAt"), m_completedAt);
		}
		object.insert(QStringLiteral("status"), sessionStatusName(m_status));
		QJsonArray observations;
		for (const auto& item : m_observations)
		{
			observations.append(item.toJson());
		}
		object.insert(QStringLiteral("observations"), observations);
		QJsonArray drafts;
		for (const auto& item : m_drafts)
		{
			drafts.append(item.toJson());
		}
		object.insert(QStringLiteral("drafts"), drafts);
		QJsonArray jobs;
		for (const auto& item : m_pendingJobs)
		{
			jobs.append(item.toJson());
		}
		object.insert(QStringLiteral("pendingJobs"), jobs);
		object.insert(QStringLiteral("gitStatus"), m_gitStatus);
		if (m_hasGit)
		{
			object.insert(QStringLiteral("git"), m_git.toJson());
		}
		else
		{
			object.insert(QStringLiteral("git"), QJsonValue::Null);
		}
		object.insert(QStringLiteral("nextSequence"), m_nextSequence);
		object.insert(QStringLiteral("nextObservationNumber"), m_nextObservationNumber);
		object.insert(QStringLiteral("nextMediaNumber"), m_nextMediaNumber);
		object.insert(QStringLiteral("nextJobNumber"), m_nextJobNumber);
		object.insert(QStringLiteral("nextDraftNumber"), m_nextDraftNumber);
		return object;
	}

	SessionState SessionState::fromJson(const QJsonObject& object)
	{
		SessionState state;
		state.m_schema = object.value(QLatin1String("schema")).toInt(3);
		state.m_project = object.value(QLatin1String("project")).toString();
		state.m_id = object.value(QLatin1String("id")).toString();
		state.m_label = object.value(QLatin1String("label")).toString();
		if (object.value(QLatin1String("projectPrompt")).isString())
		{
			state.m_projectPrompt = object.value(QLatin1String("projectPrompt")).toString();
			state.m_hasProjectPrompt = true;
		}
		if (object.value(QLatin1String("projectRepo")).isString())
		{
			state.m_projectRepo = object.value(QLatin1String("projectRepo")).toString();
			state.m_hasProjectRepo = true;
		}
		state.m_startedAt = object.value(QLatin1String("startedAt")).toString();
		state.m_endedAt = object.value(QLatin1String("endedAt")).toString();
		state.m_completedAt = object.value(QLatin1String("completedAt")).toString();
		state.m_status = sessionStatusFromName(object.value(QLatin1String("status")).toString());
		for (const auto& item : object.value(QLatin1String("observations")).toArray())
		{
			if (item.isObject())
			{
				state.m_observations.append(Observation::fromJson(item.toObject()));
			}
		}
		for (const auto& item : object.value(QLatin1String("drafts")).toArray())
		{
			if (item.isObject())
			{
				state.m_drafts.append(BugDraft::fromJson(item.toObject()));
			}
		}
		for (const auto& item : object.value(QLatin1String("pendingJobs")).toArray())
		{
			if (item.isObject())
			{
				state.m_pendingJobs.append(PendingJob::fromJson(item.toObject()));
			}
		}
		state.m_gitStatus = object.contains(QLatin1String("gitStatus"))
			? object.value(QLatin1String("gitStatus")).toString()
			: QStringLiteral("unavailable");
		if (object.value(QLatin1String("git")).isObject())
		{
			state.m_git = GitSnapshot::fromJson(object.value(QLatin1String("git")).toObject());
			state.m_hasGit = true;
		}
		state.m_nextSequence = object.contains(QLatin1String("nextSequence"))
			? static_cast<qint64>(object.value(QLatin1String("nextSequence")).toDouble())
			: static_cast<qint64>(state.m_observations.size()) + 1;
		state.m_nextObservationNumber = object.contains(QLatin1String("nextObservationNumber"))
			? object.value(QLatin1String("nextObservationNumber")).toInt()
			: state.m_observations.size() + 1;
		state.m_nextMediaNumber = object.contains(QLatin1String("nextMediaNumber"))
			? object.value(QLatin1String("nextMediaNumber")).toInt()
			: 1;
		state.m_nextJobNumber = object.contains(QLatin1String("nextJobNumber"))
			? object.value(QLatin1String("nextJobNumber")).toInt()
			: 1;
		state.m_nextDraftNumber = object.contains(QLatin1String("nextDraftNumber"))
			? object.value(QLatin1String("nextDraftNumber")).toInt()
			: 1;
		return state;
	}
} // namespace deck
