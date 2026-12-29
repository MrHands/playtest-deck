#include <QJsonValue>

#include "pendingjob.hpp"

namespace deck
{
	QString jobKindName(JobKind kind)
	{
		switch (kind)
		{
		case JobKind::Git:
			return QStringLiteral("git");
		case JobKind::Capture:
			return QStringLiteral("capture");
		case JobKind::Recording:
			return QStringLiteral("recording");
		case JobKind::Transcription:
			return QStringLiteral("transcription");
		case JobKind::DraftCapture:
			return QStringLiteral("draft-capture");
		case JobKind::DraftRecording:
			return QStringLiteral("draft-recording");
		case JobKind::DraftTranscription:
			return QStringLiteral("draft-transcription");
		}
		return QStringLiteral("git");
	}

	JobKind jobKindFromName(const QString& name)
	{
		if (name == QStringLiteral("capture"))
		{
			return JobKind::Capture;
		}
		if (name == QStringLiteral("recording"))
		{
			return JobKind::Recording;
		}
		if (name == QStringLiteral("transcription"))
		{
			return JobKind::Transcription;
		}
		if (name == QStringLiteral("draft-capture"))
		{
			return JobKind::DraftCapture;
		}
		if (name == QStringLiteral("draft-recording"))
		{
			return JobKind::DraftRecording;
		}
		if (name == QStringLiteral("draft-transcription"))
		{
			return JobKind::DraftTranscription;
		}
		return JobKind::Git;
	}

	QJsonObject PendingJob::toJson() const
	{
		QJsonObject object;
		object.insert(QStringLiteral("id"), m_id);
		object.insert(QStringLiteral("sequence"), m_sequence);
		object.insert(QStringLiteral("kind"), jobKindName(m_kind));
		if (!m_observationId.isEmpty())
		{
			object.insert(QStringLiteral("observationId"), m_observationId);
		}
		if (!m_screenshotId.isEmpty())
		{
			object.insert(QStringLiteral("screenshotId"), m_screenshotId);
		}
		if (!m_draftId.isEmpty())
		{
			object.insert(QStringLiteral("draftId"), m_draftId);
		}
		if (!m_takeId.isEmpty())
		{
			object.insert(QStringLiteral("takeId"), m_takeId);
		}
		if (!m_segmentId.isEmpty())
		{
			object.insert(QStringLiteral("segmentId"), m_segmentId);
		}
		if (!m_fieldId.isEmpty())
		{
			object.insert(QStringLiteral("fieldId"), m_fieldId);
		}
		if (m_insertionPosition >= 0)
		{
			object.insert(QStringLiteral("insertionPosition"), m_insertionPosition);
		}
		if (!m_destination.isEmpty())
		{
			object.insert(QStringLiteral("destination"), m_destination);
		}
		if (!m_audioPath.isEmpty())
		{
			object.insert(QStringLiteral("audio"), m_audioPath);
		}
		object.insert(QStringLiteral("status"), m_status);
		if (!m_error.isEmpty())
		{
			object.insert(QStringLiteral("error"), m_error);
		}
		if (m_editAfterCapture)
		{
			object.insert(QStringLiteral("editAfterCapture"), true);
		}
		return object;
	}

	PendingJob PendingJob::fromJson(const QJsonObject& object)
	{
		PendingJob job;
		job.m_id = object.value(QLatin1String("id")).toString();
		job.m_sequence = static_cast<qint64>(object.value(QLatin1String("sequence")).toDouble());
		job.m_kind = jobKindFromName(object.value(QLatin1String("kind")).toString());
		job.m_observationId = object.value(QLatin1String("observationId")).toString();
		job.m_screenshotId = object.value(QLatin1String("screenshotId")).toString();
		job.m_draftId = object.value(QLatin1String("draftId")).toString();
		job.m_takeId = object.value(QLatin1String("takeId")).toString();
		job.m_segmentId = object.value(QLatin1String("segmentId")).toString();
		job.m_fieldId = object.value(QLatin1String("fieldId")).toString();
		job.m_insertionPosition = object.value(QLatin1String("insertionPosition")).toInt(-1);
		job.m_destination = object.value(QLatin1String("destination")).toString();
		job.m_audioPath = object.value(QLatin1String("audio")).toString();
		job.m_status = object.contains(QLatin1String("status"))
			? object.value(QLatin1String("status")).toString()
			: QStringLiteral("pending");
		job.m_error = object.value(QLatin1String("error")).toString();
		job.m_editAfterCapture = object.value(QLatin1String("editAfterCapture")).toBool();
		return job;
	}
} // namespace deck
