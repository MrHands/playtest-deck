#include <QJsonArray>
#include <QJsonValue>

#include "bugdraft.hpp"

namespace deck
{
	QJsonObject DraftCapture::toJson() const
	{
		QJsonObject object;
		object.insert(QStringLiteral("id"), m_id);
		object.insert(QStringLiteral("capturedAt"), m_capturedAt);
		object.insert(QStringLiteral("status"), m_status);
		if (!m_path.isEmpty())
		{
			object.insert(QStringLiteral("image"), m_path);
		}
		if (!m_originalPath.isEmpty())
		{
			object.insert(QStringLiteral("original"), m_originalPath);
		}
		if (!m_strokesPath.isEmpty())
		{
			object.insert(QStringLiteral("strokes"), m_strokesPath);
		}
		if (!m_error.isEmpty())
		{
			object.insert(QStringLiteral("error"), m_error);
		}
		if (m_width > 0)
		{
			object.insert(QStringLiteral("width"), m_width);
		}
		if (m_height > 0)
		{
			object.insert(QStringLiteral("height"), m_height);
		}
		if (!m_strokes.isEmpty())
		{
			object.insert(QStringLiteral("strokes"), strokesToJson(m_strokes));
		}
		return object;
	}

	DraftCapture DraftCapture::fromJson(const QJsonObject& object)
	{
		DraftCapture capture;
		capture.m_id = object.value(QLatin1String("id")).toString();
		capture.m_capturedAt = object.value(QLatin1String("capturedAt")).toString();
		capture.m_status = object.contains(QLatin1String("status"))
			? object.value(QLatin1String("status")).toString()
			: QStringLiteral("pending");
		capture.m_path = object.value(QLatin1String("image")).toString();
		capture.m_originalPath = object.value(QLatin1String("original")).toString();
		capture.m_strokesPath = object.value(QLatin1String("strokes")).toString();
		capture.m_error = object.value(QLatin1String("error")).toString();
		capture.m_width = object.value(QLatin1String("width")).toInt();
		capture.m_height = object.value(QLatin1String("height")).toInt();
		capture.m_strokes = strokesFromJson(object.value(QLatin1String("strokes")).toArray());
		return capture;
	}

	QJsonObject BugDraft::toJson() const
	{
		QJsonObject object;
		object.insert(QStringLiteral("id"), m_id);
		object.insert(QStringLiteral("sequence"), m_sequence);
		object.insert(QStringLiteral("status"), m_status);
		object.insert(QStringLiteral("createdAt"), m_createdAt);
		object.insert(QStringLiteral("gitStatus"), m_gitStatus);
		if (m_hasGit)
		{
			object.insert(QStringLiteral("git"), m_git.toJson());
		}
		else
		{
			object.insert(QStringLiteral("git"), QJsonValue::Null);
		}
		object.insert(QStringLiteral("capture"), m_capture.toJson());
		if (!m_title.isEmpty())
		{
			object.insert(QStringLiteral("title"), m_title);
		}
		if (!m_comments.isEmpty())
		{
			object.insert(QStringLiteral("comments"), m_comments);
		}
		if (!m_details.isEmpty())
		{
			object.insert(QStringLiteral("details"), m_details.toJson());
		}
		QJsonArray takes;
		for (const auto& take : m_takes)
		{
			takes.append(take.toJson());
		}
		object.insert(QStringLiteral("takes"), takes);
		if (!m_suspendedObservationId.isEmpty())
		{
			object.insert(QStringLiteral("suspendedObservationId"), m_suspendedObservationId);
		}
		object.insert(QStringLiteral("resumeAfterClosing"), m_resumeAfterClosing);
		object.insert(QStringLiteral("resumeDecided"), m_resumeDecided);
		return object;
	}

	BugDraft BugDraft::fromJson(const QJsonObject& object)
	{
		BugDraft draft;
		draft.m_id = object.value(QLatin1String("id")).toString();
		draft.m_sequence = static_cast<qint64>(object.value(QLatin1String("sequence")).toDouble());
		if (object.contains(QLatin1String("status")))
		{
			draft.m_status = object.value(QLatin1String("status")).toString();
		}
		draft.m_createdAt = object.value(QLatin1String("createdAt")).toString();
		draft.m_gitStatus = object.contains(QLatin1String("gitStatus"))
			? object.value(QLatin1String("gitStatus")).toString()
			: QStringLiteral("unavailable");
		if (object.value(QLatin1String("git")).isObject())
		{
			draft.m_git = GitSnapshot::fromJson(object.value(QLatin1String("git")).toObject());
			draft.m_hasGit = true;
		}
		if (object.value(QLatin1String("capture")).isObject())
		{
			draft.m_capture =
				DraftCapture::fromJson(object.value(QLatin1String("capture")).toObject());
		}
		draft.m_title = object.value(QLatin1String("title")).toString();
		draft.m_comments = object.value(QLatin1String("comments")).toString();
		if (object.value(QLatin1String("details")).isObject())
		{
			draft.m_details =
				BugDetails::fromJson(object.value(QLatin1String("details")).toObject());
		}
		for (const auto& item : object.value(QLatin1String("takes")).toArray())
		{
			if (item.isObject())
			{
				draft.m_takes.append(TakeRecord::fromJson(item.toObject()));
			}
		}
		draft.m_suspendedObservationId =
			object.value(QLatin1String("suspendedObservationId")).toString();
		draft.m_resumeAfterClosing = object.value(QLatin1String("resumeAfterClosing")).toBool();
		draft.m_resumeDecided = object.value(QLatin1String("resumeDecided")).toBool();
		return draft;
	}

	bool BugPolicy::shouldSuspendNote(bool noteRecording, bool noteStopping)
	{
		return noteRecording && !noteStopping;
	}

	bool BugPolicy::mayResumeNote(const ResumeContext& context)
	{
		return context.m_sameActiveSession && context.m_userExpectsRecording &&
			!context.m_explicitStop && !context.m_deviceLost && !context.m_sessionEnded &&
			!context.m_restarted;
	}

	bool BugPolicy::shouldOfferResume(const ResumeContext& context)
	{
		return context.m_sameActiveSession && context.m_userExpectsRecording &&
			!context.m_explicitStop && !context.m_deviceLost && !context.m_sessionEnded;
	}
} // namespace deck
