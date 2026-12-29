#pragma once

#include <QJsonObject>
#include <QString>

namespace deck
{
	enum class JobKind
	{
		Git,
		Capture,
		Recording,
		Transcription,
		DraftCapture,
		DraftRecording,
		DraftTranscription
	};

	struct PendingJob
	{
		QString m_id;
		qint64 m_sequence = 0;
		JobKind m_kind = JobKind::Git;
		QString m_observationId;
		QString m_screenshotId;
		QString m_draftId;
		QString m_takeId;
		QString m_segmentId;
		QString m_fieldId;
		int m_insertionPosition = -1;
		QString m_destination;
		QString m_audioPath;
		QString m_status = QStringLiteral("pending");
		QString m_error;
		bool m_editAfterCapture = false;

		QJsonObject toJson() const;
		static PendingJob fromJson(const QJsonObject& object);
	};

	QString jobKindName(JobKind kind);
	JobKind jobKindFromName(const QString& name);
} // namespace deck
