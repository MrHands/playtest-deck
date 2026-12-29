#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QMetaType>
#include <QString>
#include <QVector>
#include <optional>

#include "command.hpp"

namespace deck
{
	struct GitSnapshot
	{
		QString m_revision;
		bool m_dirty = false;
		QJsonObject toJson() const;
		static GitSnapshot fromJson(const QJsonObject& object);
	};

	struct GitSnapshotResult
	{
		std::optional<GitSnapshot> m_snapshot;
		QString m_error;
		bool available() const
		{
			return m_snapshot.has_value();
		}
	};

	struct TranscriptionSegment
	{
		double m_start = 0;
		double m_end = 0;
		QString m_text;
		QJsonObject toJson() const;
		static TranscriptionSegment fromJson(const QJsonObject& object);
	};

	struct TranscriptResult
	{
		QString m_text;
		QString m_language;
		QVector<TranscriptionSegment> m_segments;
	};

	struct ScreenshotRecord
	{
		QString m_id;
		ObservationKind m_kind = ObservationKind::Screenshot;
		QString m_capturedAt;
		QString m_path;
		QString m_originalPath;
		QString m_strokesPath;
		QString m_status = QStringLiteral("pending");
		QString m_error;
		int m_width = 0;
		int m_height = 0;
		int m_revision = 0;
		QJsonObject toJson() const;
		static ScreenshotRecord fromJson(const QJsonObject& object);
	};

	struct AudioSegment
	{
		QString m_id;
		QString m_path;
		QString m_startedAt;
		QString m_endedAt;
		QString m_status = QStringLiteral("recording");
		QString m_error;
		QString m_transcript;
		QString m_transcriptStatus = QStringLiteral("none");
		QString m_transcriptError;
		bool m_available = false;
		QJsonObject toJson() const;
		static AudioSegment fromJson(const QJsonObject& object);
	};

	struct TakeRecord
	{
		QString m_id;
		QString m_draftId;
		QString m_fieldId;
		int m_insertionPosition = -1;
		QString m_fieldSnapshot;
		QString m_audioPath;
		QString m_createdAt;
		QString m_status = QStringLiteral("recording");
		QString m_transcript;
		QString m_language;
		QString m_error;
		QVector<TranscriptionSegment> m_segments;
		bool m_audioAvailable = false;
		bool m_inserted = false;
		bool m_needsReview = false;
		QJsonObject toJson() const;
		static TakeRecord fromJson(const QJsonObject& object);
	};

	struct BugDetails
	{
		QString m_severity;
		QString m_system;
		QString m_steps;
		QString m_expected;
		QString m_actual;
		bool isEmpty() const;
		QJsonObject toJson() const;
		static BugDetails fromJson(const QJsonObject& object);
	};

	struct Observation
	{
		QString m_id;
		qint64 m_sequence = 0;
		ObservationKind m_kind = ObservationKind::Observation;
		QString m_capturedAt;
		QVector<ScreenshotRecord> m_screenshots;
		GitSnapshot m_git;
		bool m_hasGit = false;
		QString m_gitStatus = QStringLiteral("pending");
		QString m_recordingStatus = QStringLiteral("none");
		QString m_recordingError;
		QString m_audioPath;
		bool m_audioAvailable = false;
		QVector<AudioSegment> m_audioSegments;
		QVector<TakeRecord> m_takes;
		QString m_transcriptStatus = QStringLiteral("none");
		QString m_transcript;
		QString m_editedTranscript;
		bool m_hasEditedTranscript = false;
		QString m_language;
		QVector<TranscriptionSegment> m_segments;
		QString m_transcriptError;
		bool m_structuredBug = false;
		QString m_title;
		QString m_comments;
		BugDetails m_bugDetails;

		QJsonObject toJson() const;
		static Observation fromJson(const QJsonObject& object);
	};

	bool observationBusy(const Observation& observation);
	QVector<ScreenshotRecord> observationShots(const Observation& observation);
} // namespace deck

Q_DECLARE_METATYPE(deck::GitSnapshotResult)
Q_DECLARE_METATYPE(deck::TranscriptResult)
