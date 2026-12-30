#pragma once

#include <QJsonObject>
#include <QString>
#include <optional>

namespace deck
{
	enum class ObservationKind
	{
		Observation,
		Bug,
		Positive,
		Screenshot,
		Bookmark
	};

	enum class CommandType
	{
		StartSession,
		EndSession,
		ToggleNote,
		CaptureScreenshot,
		DrawAndSave,
		ReportBug,
		DictateField,
		StopFieldDictation,
		SaveBugDraft,
		SaveBug,
		DiscardBugDraft,
		RetryDraftTake,
		ResumeNote,
		RetryTranscription,
		RetrySave,
		Show,
		Hide,
		Status
	};

	struct Command
	{
		QString m_requestId;
		CommandType m_type = CommandType::Status;
		QString m_project;
		ObservationKind m_kind = ObservationKind::Observation;
		QString m_sessionId;
		QString m_observationId;
		QString m_draftId;
		QString m_fieldId;
		int m_insertionPosition = -1;
		QString m_text;
		bool m_editAfterCapture = false;
	};

	struct CommandResult
	{
		bool m_accepted = false;
		bool m_stale = false;
		int m_statusCode = 200;
		QString m_requestId;
		QString m_error;
		QJsonObject m_payload;

		static CommandResult success(const QString& requestId, QJsonObject payload = {});
		static CommandResult
		failure(int statusCode, const QString& message, const QString& requestId = {});
		QJsonObject toJson() const;
	};

	QString observationKindName(ObservationKind kind);
	std::optional<ObservationKind> observationKindFromName(const QString& name);
	bool isValidObservationKindName(const QString& name);
	QString commandTypeName(CommandType type);
} // namespace deck
