#include "../storage/projectstore.hpp"
#include "commandrouter.hpp"

namespace deck
{
	CommandRouter::CommandRouter(SessionController* controller) : m_controller(controller)
	{
	}

	void CommandRouter::setReportHandler(std::function<QJsonObject()> handler)
	{
		m_reportHandler = std::move(handler);
	}

	QJsonObject CommandRouter::handle(const QJsonObject& request)
	{
		const QString id = request.value(QLatin1String("id")).toString();
		const QString command = request.value(QLatin1String("command")).toString();
		const QString project = request.value(QLatin1String("project")).toString();
		if (!project.isEmpty() && !ProjectStore::validId(project))
		{
			return CommandResult::failure(400, QStringLiteral("Invalid project id"), id).toJson();
		}
		Command parsed;
		parsed.m_requestId = id;
		parsed.m_project = project;
		if (command == QStringLiteral("show"))
		{
			parsed.m_type = CommandType::Show;
		}
		else if (command == QStringLiteral("hide"))
		{
			parsed.m_type = CommandType::Hide;
		}
		else if (command == QStringLiteral("status"))
		{
			parsed.m_type = CommandType::Status;
		}
		else if (command == QStringLiteral("start"))
		{
			if (!ProjectStore::validId(project))
			{
				return CommandResult::failure(400, QStringLiteral("Project is required"), id)
					.toJson();
			}
			parsed.m_type = CommandType::StartSession;
		}
		else if (command == QStringLiteral("end"))
		{
			parsed.m_type = CommandType::EndSession;
		}
		else if (command == QStringLiteral("screenshot") || command == QStringLiteral("capture"))
		{
			parsed.m_type = CommandType::CaptureScreenshot;
			parsed.m_kind = ObservationKind::Screenshot;
		}
		else if (command == QStringLiteral("bookmark"))
		{
			parsed.m_type = CommandType::CaptureScreenshot;
			parsed.m_kind = ObservationKind::Bookmark;
		}
		else if (command == QStringLiteral("draw"))
		{
			parsed.m_type = CommandType::DrawAndSave;
			parsed.m_kind = ObservationKind::Screenshot;
			parsed.m_editAfterCapture = true;
		}
		else if (command == QStringLiteral("positive") || command == QStringLiteral("love"))
		{
			parsed.m_type = CommandType::ToggleNote;
			parsed.m_kind = ObservationKind::Positive;
		}
		else if (command == QStringLiteral("bug"))
		{
			parsed.m_type = CommandType::ReportBug;
		}
		else if (command == QStringLiteral("dictate"))
		{
			const bool fieldBound = request.contains(QLatin1String("draftId")) ||
				request.contains(QLatin1String("fieldId")) ||
				request.contains(QLatin1String("insertionPosition"));
			if (fieldBound)
			{
				parsed.m_type = CommandType::DictateField;
				parsed.m_draftId = request.value(QLatin1String("draftId")).toString();
				parsed.m_fieldId =
					request.value(QLatin1String("fieldId")).toString(QStringLiteral("comments"));
				parsed.m_insertionPosition =
					request.value(QLatin1String("insertionPosition")).toInt(-1);
				parsed.m_text = request.value(QLatin1String("text")).toString();
			}
			else
			{
				parsed.m_type = CommandType::ToggleNote;
				parsed.m_kind = ObservationKind::Observation;
			}
		}
		else if (command == QStringLiteral("stop-dictation"))
		{
			parsed.m_type = CommandType::StopFieldDictation;
			parsed.m_draftId = request.value(QLatin1String("draftId")).toString();
		}
		else if (command == QStringLiteral("save-bug"))
		{
			parsed.m_type = CommandType::SaveBug;
			parsed.m_draftId = request.value(QLatin1String("draftId")).toString();
		}
		else if (command == QStringLiteral("save-bug-draft"))
		{
			parsed.m_type = CommandType::SaveBugDraft;
			parsed.m_draftId = request.value(QLatin1String("draftId")).toString();
		}
		else if (command == QStringLiteral("discard-bug-draft"))
		{
			parsed.m_type = CommandType::DiscardBugDraft;
			parsed.m_draftId = request.value(QLatin1String("draftId")).toString();
		}
		else if (command == QStringLiteral("retry"))
		{
			parsed.m_type = CommandType::RetryTranscription;
			parsed.m_sessionId = request.value(QLatin1String("sessionId")).toString();
			parsed.m_observationId = request.value(QLatin1String("observationId")).toString();
			if (project.isEmpty() || parsed.m_sessionId.isEmpty() ||
				parsed.m_observationId.isEmpty())
			{
				return CommandResult::failure(
						   400, QStringLiteral("retry requires PROJECT SESSION ENTRY"), id
				)
					.toJson();
			}
		}
		else if (command == QStringLiteral("retry-save"))
		{
			parsed.m_type = CommandType::RetrySave;
		}
		else if (command == QStringLiteral("report"))
		{
			if (!m_reportHandler)
			{
				return CommandResult::failure(
						   501, QStringLiteral("Portable report export is not available yet"), id
				)
					.toJson();
			}
			QJsonObject payload = m_reportHandler();
			if (payload.contains(QLatin1String("_error")))
			{
				return CommandResult::failure(
						   500, payload.value(QLatin1String("_error")).toString(), id
				)
					.toJson();
			}
			return CommandResult::success(id, payload).toJson();
		}
		else
		{
			return CommandResult::failure(400, QStringLiteral("Unknown command"), id).toJson();
		}
		return m_controller->execute(parsed).toJson();
	}
} // namespace deck
