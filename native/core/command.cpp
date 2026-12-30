#include <QJsonValue>

#include "command.hpp"

namespace deck
{
	CommandResult CommandResult::success(const QString& requestId, QJsonObject payload)
	{
		CommandResult result;
		result.m_accepted = true;
		result.m_statusCode = 202;
		result.m_requestId = requestId;
		result.m_payload = std::move(payload);
		return result;
	}

	CommandResult
	CommandResult::failure(int statusCode, const QString& message, const QString& requestId)
	{
		CommandResult result;
		result.m_statusCode = statusCode;
		result.m_requestId = requestId;
		result.m_error = message;
		return result;
	}

	QJsonObject CommandResult::toJson() const
	{
		QJsonObject object;
		if (!m_requestId.isEmpty())
		{
			object.insert(QStringLiteral("id"), m_requestId);
		}
		object.insert(QStringLiteral("accepted"), m_accepted);
		object.insert(QStringLiteral("statusCode"), m_statusCode);
		if (m_stale)
		{
			object.insert(QStringLiteral("stale"), true);
		}
		if (!m_error.isEmpty())
		{
			object.insert(QStringLiteral("error"), m_error);
		}
		for (auto it = m_payload.constBegin(); it != m_payload.constEnd(); ++it)
		{
			if (!object.contains(it.key()))
			{
				object.insert(it.key(), it.value());
			}
		}
		return object;
	}

	QString observationKindName(ObservationKind kind)
	{
		switch (kind)
		{
		case ObservationKind::Observation:
			return QStringLiteral("observation");
		case ObservationKind::Bug:
			return QStringLiteral("bug");
		case ObservationKind::Positive:
			return QStringLiteral("positive");
		case ObservationKind::Screenshot:
			return QStringLiteral("screenshot");
		case ObservationKind::Bookmark:
			return QStringLiteral("bookmark");
		}
		return QStringLiteral("observation");
	}

	std::optional<ObservationKind> observationKindFromName(const QString& name)
	{
		if (name == QStringLiteral("observation"))
		{
			return ObservationKind::Observation;
		}
		if (name == QStringLiteral("bug"))
		{
			return ObservationKind::Bug;
		}
		if (name == QStringLiteral("positive"))
		{
			return ObservationKind::Positive;
		}
		if (name == QStringLiteral("screenshot"))
		{
			return ObservationKind::Screenshot;
		}
		if (name == QStringLiteral("bookmark"))
		{
			return ObservationKind::Bookmark;
		}
		return std::nullopt;
	}

	bool isValidObservationKindName(const QString& name)
	{
		return observationKindFromName(name).has_value();
	}

	QString commandTypeName(CommandType type)
	{
		switch (type)
		{
		case CommandType::StartSession:
			return QStringLiteral("start");
		case CommandType::EndSession:
			return QStringLiteral("end");
		case CommandType::ToggleNote:
			return QStringLiteral("toggle");
		case CommandType::CaptureScreenshot:
			return QStringLiteral("capture");
		case CommandType::DrawAndSave:
			return QStringLiteral("draw");
		case CommandType::ReportBug:
			return QStringLiteral("bug");
		case CommandType::DictateField:
			return QStringLiteral("dictate-field");
		case CommandType::StopFieldDictation:
			return QStringLiteral("stop-field-dictation");
		case CommandType::SaveBugDraft:
			return QStringLiteral("save-bug-draft");
		case CommandType::SaveBug:
			return QStringLiteral("save-bug");
		case CommandType::DiscardBugDraft:
			return QStringLiteral("discard-bug-draft");
		case CommandType::RetryDraftTake:
			return QStringLiteral("retry-bug-take");
		case CommandType::ResumeNote:
			return QStringLiteral("resume-note");
		case CommandType::RetryTranscription:
			return QStringLiteral("retry");
		case CommandType::RetrySave:
			return QStringLiteral("retry-save");
		case CommandType::Show:
			return QStringLiteral("show");
		case CommandType::Hide:
			return QStringLiteral("hide");
		case CommandType::Status:
			return QStringLiteral("status");
		}
		return QStringLiteral("unknown");
	}
} // namespace deck
