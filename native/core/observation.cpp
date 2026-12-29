#include <QJsonValue>

#include "observation.hpp"

namespace deck
{
	namespace
	{
		QString stringValue(const QJsonObject& object, const char* key)
		{
			return object.value(QLatin1String(key)).toString();
		}

		QJsonArray segmentsToJson(const QVector<TranscriptionSegment>& segments)
		{
			QJsonArray array;
			for (const auto& segment : segments)
			{
				array.append(segment.toJson());
			}
			return array;
		}

		QVector<TranscriptionSegment> segmentsFromJson(const QJsonValue& value)
		{
			QVector<TranscriptionSegment> segments;
			for (const auto& item : value.toArray())
			{
				if (item.isObject())
				{
					segments.append(TranscriptionSegment::fromJson(item.toObject()));
				}
			}
			return segments;
		}
	} // namespace

	QJsonObject GitSnapshot::toJson() const
	{
		QJsonObject object;
		object.insert(QStringLiteral("revision"), m_revision);
		object.insert(QStringLiteral("dirty"), m_dirty);
		return object;
	}

	GitSnapshot GitSnapshot::fromJson(const QJsonObject& object)
	{
		GitSnapshot snapshot;
		snapshot.m_revision = stringValue(object, "revision");
		snapshot.m_dirty = object.value(QLatin1String("dirty")).toBool();
		return snapshot;
	}

	QJsonObject TranscriptionSegment::toJson() const
	{
		QJsonObject object;
		object.insert(QStringLiteral("start"), m_start);
		object.insert(QStringLiteral("end"), m_end);
		object.insert(QStringLiteral("text"), m_text);
		return object;
	}

	TranscriptionSegment TranscriptionSegment::fromJson(const QJsonObject& object)
	{
		TranscriptionSegment segment;
		segment.m_start = object.value(QLatin1String("start")).toDouble();
		segment.m_end = object.value(QLatin1String("end")).toDouble();
		segment.m_text = stringValue(object, "text");
		return segment;
	}

	QJsonObject ScreenshotRecord::toJson() const
	{
		QJsonObject object;
		if (!m_id.isEmpty())
		{
			object.insert(QStringLiteral("id"), m_id);
		}
		object.insert(QStringLiteral("kind"), observationKindName(m_kind));
		object.insert(QStringLiteral("capturedAt"), m_capturedAt);
		object.insert(QStringLiteral("screenshot"), m_path);
		if (!m_originalPath.isEmpty())
		{
			object.insert(QStringLiteral("original"), m_originalPath);
		}
		if (!m_strokesPath.isEmpty())
		{
			object.insert(QStringLiteral("strokes"), m_strokesPath);
		}
		object.insert(QStringLiteral("screenshotStatus"), m_status);
		if (!m_error.isEmpty())
		{
			object.insert(QStringLiteral("screenshotError"), m_error);
		}
		if (m_width > 0)
		{
			object.insert(QStringLiteral("width"), m_width);
		}
		if (m_height > 0)
		{
			object.insert(QStringLiteral("height"), m_height);
		}
		if (m_revision > 0)
		{
			object.insert(QStringLiteral("revision"), m_revision);
		}
		return object;
	}

	ScreenshotRecord ScreenshotRecord::fromJson(const QJsonObject& object)
	{
		ScreenshotRecord record;
		record.m_id = stringValue(object, "id");
		if (object.contains(QLatin1String("kind")))
		{
			record.m_kind = observationKindFromName(stringValue(object, "kind"))
								.value_or(ObservationKind::Screenshot);
		}
		record.m_capturedAt = stringValue(object, "capturedAt");
		record.m_path = stringValue(object, "screenshot");
		record.m_originalPath = stringValue(object, "original");
		record.m_strokesPath = stringValue(object, "strokes");
		record.m_status = object.contains(QLatin1String("screenshotStatus"))
			? stringValue(object, "screenshotStatus")
			: QStringLiteral("pending");
		record.m_error = stringValue(object, "screenshotError");
		record.m_width = object.value(QLatin1String("width")).toInt();
		record.m_height = object.value(QLatin1String("height")).toInt();
		record.m_revision = object.value(QLatin1String("revision")).toInt();
		return record;
	}

	QJsonObject AudioSegment::toJson() const
	{
		QJsonObject object;
		object.insert(QStringLiteral("id"), m_id);
		object.insert(QStringLiteral("path"), m_path);
		if (!m_startedAt.isEmpty())
		{
			object.insert(QStringLiteral("startedAt"), m_startedAt);
		}
		if (!m_endedAt.isEmpty())
		{
			object.insert(QStringLiteral("endedAt"), m_endedAt);
		}
		object.insert(QStringLiteral("status"), m_status);
		if (!m_error.isEmpty())
		{
			object.insert(QStringLiteral("error"), m_error);
		}
		if (!m_transcript.isEmpty())
		{
			object.insert(QStringLiteral("transcript"), m_transcript);
		}
		if (m_transcriptStatus != QStringLiteral("none"))
		{
			object.insert(QStringLiteral("transcriptStatus"), m_transcriptStatus);
		}
		if (!m_transcriptError.isEmpty())
		{
			object.insert(QStringLiteral("transcriptError"), m_transcriptError);
		}
		if (m_available)
		{
			object.insert(QStringLiteral("available"), true);
		}
		return object;
	}

	AudioSegment AudioSegment::fromJson(const QJsonObject& object)
	{
		AudioSegment segment;
		segment.m_id = stringValue(object, "id");
		segment.m_path = stringValue(object, "path");
		segment.m_startedAt = stringValue(object, "startedAt");
		segment.m_endedAt = stringValue(object, "endedAt");
		if (object.contains(QLatin1String("status")))
		{
			segment.m_status = stringValue(object, "status");
		}
		segment.m_error = stringValue(object, "error");
		segment.m_transcript = stringValue(object, "transcript");
		segment.m_transcriptStatus = object.contains(QLatin1String("transcriptStatus"))
			? stringValue(object, "transcriptStatus")
			: QStringLiteral("none");
		segment.m_transcriptError = stringValue(object, "transcriptError");
		segment.m_available = object.value(QLatin1String("available")).toBool();
		return segment;
	}

	QJsonObject TakeRecord::toJson() const
	{
		QJsonObject object;
		object.insert(QStringLiteral("id"), m_id);
		object.insert(QStringLiteral("draftId"), m_draftId);
		object.insert(QStringLiteral("fieldId"), m_fieldId);
		object.insert(QStringLiteral("insertionPosition"), m_insertionPosition);
		if (!m_fieldSnapshot.isEmpty())
		{
			object.insert(QStringLiteral("fieldSnapshot"), m_fieldSnapshot);
		}
		object.insert(QStringLiteral("audio"), m_audioPath);
		object.insert(QStringLiteral("createdAt"), m_createdAt);
		object.insert(QStringLiteral("status"), m_status);
		if (!m_transcript.isEmpty())
		{
			object.insert(QStringLiteral("rawTranscript"), m_transcript);
		}
		if (!m_language.isEmpty())
		{
			object.insert(QStringLiteral("language"), m_language);
		}
		if (!m_segments.isEmpty())
		{
			object.insert(QStringLiteral("segments"), segmentsToJson(m_segments));
		}
		if (!m_error.isEmpty())
		{
			object.insert(QStringLiteral("error"), m_error);
		}
		if (m_audioAvailable)
		{
			object.insert(QStringLiteral("audioAvailable"), true);
		}
		if (m_inserted)
		{
			object.insert(QStringLiteral("inserted"), true);
		}
		if (m_needsReview)
		{
			object.insert(QStringLiteral("needsReview"), true);
		}
		return object;
	}

	TakeRecord TakeRecord::fromJson(const QJsonObject& object)
	{
		TakeRecord take;
		take.m_id = stringValue(object, "id");
		take.m_draftId = stringValue(object, "draftId");
		take.m_fieldId = stringValue(object, "fieldId");
		take.m_insertionPosition = object.value(QLatin1String("insertionPosition")).toInt(-1);
		take.m_fieldSnapshot = stringValue(object, "fieldSnapshot");
		take.m_audioPath = stringValue(object, "audio");
		take.m_createdAt = stringValue(object, "createdAt");
		if (object.contains(QLatin1String("status")))
		{
			take.m_status = stringValue(object, "status");
		}
		take.m_transcript = stringValue(object, "rawTranscript");
		take.m_language = stringValue(object, "language");
		take.m_segments = segmentsFromJson(object.value(QLatin1String("segments")));
		take.m_error = stringValue(object, "error");
		take.m_audioAvailable = object.value(QLatin1String("audioAvailable")).toBool();
		take.m_inserted = object.value(QLatin1String("inserted")).toBool();
		take.m_needsReview = object.value(QLatin1String("needsReview")).toBool();
		return take;
	}

	bool BugDetails::isEmpty() const
	{
		return m_severity.isEmpty() && m_system.isEmpty() && m_steps.isEmpty() &&
			m_expected.isEmpty() && m_actual.isEmpty();
	}

	QJsonObject BugDetails::toJson() const
	{
		QJsonObject object;
		if (!m_severity.isEmpty())
		{
			object.insert(QStringLiteral("severity"), m_severity);
		}
		if (!m_system.isEmpty())
		{
			object.insert(QStringLiteral("system"), m_system);
		}
		if (!m_steps.isEmpty())
		{
			object.insert(QStringLiteral("steps"), m_steps);
		}
		if (!m_expected.isEmpty())
		{
			object.insert(QStringLiteral("expected"), m_expected);
		}
		if (!m_actual.isEmpty())
		{
			object.insert(QStringLiteral("actual"), m_actual);
		}
		return object;
	}

	BugDetails BugDetails::fromJson(const QJsonObject& object)
	{
		BugDetails details;
		details.m_severity = stringValue(object, "severity");
		details.m_system = stringValue(object, "system");
		details.m_steps = stringValue(object, "steps");
		details.m_expected = stringValue(object, "expected");
		details.m_actual = stringValue(object, "actual");
		return details;
	}

	QJsonObject Observation::toJson() const
	{
		QJsonObject object;
		object.insert(QStringLiteral("id"), m_id);
		object.insert(QStringLiteral("sequence"), m_sequence);
		object.insert(QStringLiteral("kind"), observationKindName(m_kind));
		object.insert(QStringLiteral("capturedAt"), m_capturedAt);
		QJsonArray shots;
		for (const auto& shot : m_screenshots)
		{
			shots.append(shot.toJson());
		}
		object.insert(QStringLiteral("screenshots"), shots);
		object.insert(QStringLiteral("gitStatus"), m_gitStatus);
		if (m_hasGit)
		{
			object.insert(QStringLiteral("git"), m_git.toJson());
		}
		else
		{
			object.insert(QStringLiteral("git"), QJsonValue::Null);
		}
		object.insert(QStringLiteral("recordingStatus"), m_recordingStatus);
		if (!m_recordingError.isEmpty())
		{
			object.insert(QStringLiteral("recordingError"), m_recordingError);
		}
		if (!m_audioPath.isEmpty())
		{
			object.insert(QStringLiteral("audio"), m_audioPath);
		}
		if (m_audioAvailable)
		{
			object.insert(QStringLiteral("audioAvailable"), true);
		}
		if (!m_audioSegments.isEmpty())
		{
			QJsonArray segments;
			for (const auto& segment : m_audioSegments)
			{
				segments.append(segment.toJson());
			}
			object.insert(QStringLiteral("audioSegments"), segments);
		}
		if (!m_takes.isEmpty())
		{
			QJsonArray takes;
			for (const auto& take : m_takes)
			{
				takes.append(take.toJson());
			}
			object.insert(QStringLiteral("takes"), takes);
		}
		object.insert(QStringLiteral("transcriptStatus"), m_transcriptStatus);
		if (!m_transcript.isEmpty())
		{
			object.insert(QStringLiteral("transcript"), m_transcript);
		}
		if (m_hasEditedTranscript)
		{
			object.insert(QStringLiteral("editedTranscript"), m_editedTranscript);
		}
		if (!m_language.isEmpty())
		{
			object.insert(QStringLiteral("language"), m_language);
		}
		if (!m_segments.isEmpty())
		{
			object.insert(QStringLiteral("segments"), segmentsToJson(m_segments));
		}
		if (!m_transcriptError.isEmpty())
		{
			object.insert(QStringLiteral("transcriptError"), m_transcriptError);
		}
		if (m_structuredBug)
		{
			object.insert(QStringLiteral("structuredBug"), true);
		}
		if (!m_title.isEmpty())
		{
			object.insert(QStringLiteral("title"), m_title);
		}
		if (!m_comments.isEmpty())
		{
			object.insert(QStringLiteral("comments"), m_comments);
		}
		if (!m_bugDetails.isEmpty())
		{
			object.insert(QStringLiteral("bugDetails"), m_bugDetails.toJson());
		}
		return object;
	}

	Observation Observation::fromJson(const QJsonObject& object)
	{
		Observation observation;
		observation.m_id = stringValue(object, "id");
		observation.m_sequence =
			static_cast<qint64>(object.value(QLatin1String("sequence")).toDouble());
		observation.m_kind = observationKindFromName(stringValue(object, "kind"))
								 .value_or(ObservationKind::Observation);
		observation.m_capturedAt = stringValue(object, "capturedAt");
		for (const auto& item : object.value(QLatin1String("screenshots")).toArray())
		{
			if (item.isObject())
			{
				observation.m_screenshots.append(ScreenshotRecord::fromJson(item.toObject()));
			}
		}
		observation.m_gitStatus = object.contains(QLatin1String("gitStatus"))
			? stringValue(object, "gitStatus")
			: QStringLiteral("unavailable");
		if (object.value(QLatin1String("git")).isObject())
		{
			observation.m_git =
				GitSnapshot::fromJson(object.value(QLatin1String("git")).toObject());
			observation.m_hasGit = true;
		}
		observation.m_recordingStatus = object.contains(QLatin1String("recordingStatus"))
			? stringValue(object, "recordingStatus")
			: QStringLiteral("none");
		observation.m_recordingError = stringValue(object, "recordingError");
		observation.m_audioPath = stringValue(object, "audio");
		observation.m_audioAvailable = object.value(QLatin1String("audioAvailable")).toBool();
		for (const auto& item : object.value(QLatin1String("audioSegments")).toArray())
		{
			if (item.isObject())
			{
				observation.m_audioSegments.append(AudioSegment::fromJson(item.toObject()));
			}
		}
		for (const auto& item : object.value(QLatin1String("takes")).toArray())
		{
			if (item.isObject())
			{
				observation.m_takes.append(TakeRecord::fromJson(item.toObject()));
			}
		}
		observation.m_transcriptStatus = object.contains(QLatin1String("transcriptStatus"))
			? stringValue(object, "transcriptStatus")
			: QStringLiteral("none");
		observation.m_transcript = stringValue(object, "transcript");
		observation.m_hasEditedTranscript = object.contains(QLatin1String("editedTranscript"));
		observation.m_editedTranscript = stringValue(object, "editedTranscript");
		observation.m_language = stringValue(object, "language");
		observation.m_segments = segmentsFromJson(object.value(QLatin1String("segments")));
		observation.m_transcriptError = stringValue(object, "transcriptError");
		observation.m_structuredBug = object.value(QLatin1String("structuredBug")).toBool();
		observation.m_title = stringValue(object, "title");
		observation.m_comments = stringValue(object, "comments");
		if (object.value(QLatin1String("bugDetails")).isObject())
		{
			observation.m_bugDetails =
				BugDetails::fromJson(object.value(QLatin1String("bugDetails")).toObject());
		}
		return observation;
	}

	bool observationBusy(const Observation& observation)
	{
		if (observation.m_recordingStatus == QStringLiteral("recording") ||
			observation.m_recordingStatus == QStringLiteral("stopping"))
		{
			return true;
		}
		if (observation.m_transcriptStatus == QStringLiteral("queued") ||
			observation.m_transcriptStatus == QStringLiteral("transcribing"))
		{
			return true;
		}
		for (const auto& shot : observation.m_screenshots)
		{
			if (shot.m_status == QStringLiteral("pending"))
			{
				return true;
			}
		}
		return observation.m_gitStatus == QStringLiteral("pending");
	}

	QVector<ScreenshotRecord> observationShots(const Observation& observation)
	{
		return observation.m_screenshots;
	}
} // namespace deck
