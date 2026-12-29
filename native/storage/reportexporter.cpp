#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStringList>
#include <utility>

#include "reportexporter.hpp"

namespace deck
{
	namespace
	{
		QString cleanHtml(const QString& value)
		{
			QString result = value;
			result.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
			result.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
			result.replace(QLatin1Char('>'), QStringLiteral("&gt;"));
			return result;
		}

		QString singleLine(const QString& value)
		{
			QString result = cleanHtml(value);
			result.replace(QLatin1Char('\r'), QLatin1Char(' '));
			result.replace(QLatin1Char('\n'), QLatin1Char(' '));
			return result;
		}

		QString formatTime(const QString& value)
		{
			if (value.isEmpty())
			{
				return QStringLiteral("—");
			}
			const QDateTime parsed = QDateTime::fromString(value, Qt::ISODateWithMs);
			if (!parsed.isValid())
			{
				return value;
			}
			return parsed.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
		}

		QString kindLabel(ObservationKind kind)
		{
			switch (kind)
			{
			case ObservationKind::Observation:
				return QStringLiteral("Observation");
			case ObservationKind::Bug:
				return QStringLiteral("Bug");
			case ObservationKind::Positive:
				return QStringLiteral("Positive finding");
			case ObservationKind::Screenshot:
				return QStringLiteral("Screenshot");
			case ObservationKind::Bookmark:
				return QStringLiteral("Bookmark");
			}
			return QStringLiteral("Observation");
		}

		void appendQuoted(QStringList& out, const QString& text)
		{
			const QString cleaned = cleanHtml(text);
			const QStringList lines = cleaned.split(QRegularExpression(QStringLiteral("\\r?\\n")));
			for (const QString& line : lines)
			{
				out.append(QStringLiteral("> ") + line);
			}
		}

		bool writeAtomically(
			const QString& path,
			const QByteArray& bytes,
			const ReportExporter::AtomicWriter& writer,
			QString* error
		)
		{
			if (writer)
			{
				return writer(path, bytes, error);
			}
			QDir().mkpath(QFileInfo(path).absolutePath());
			QSaveFile file(path);
			if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() ||
				!file.commit())
			{
				if (error)
				{
					*error = file.errorString();
				}
				return false;
			}
			return true;
		}
	} // namespace

	void ReportExporter::setAtomicWriter(AtomicWriter writer)
	{
		m_writer = std::move(writer);
	}

	QString ReportExporter::renderMarkdown(const SessionState& session)
	{
		QStringList out;
		out.append(
			QStringLiteral("# ") + singleLine(session.m_label) + QStringLiteral(" — Playtest ") +
			session.m_id
		);
		out.append(QString());
		out.append(QStringLiteral("- Started: ") + formatTime(session.m_startedAt));
		out.append(QStringLiteral("- Ended: ") + formatTime(session.m_endedAt));
		out.append(QStringLiteral("- Status: ") + sessionStatusName(session.m_status));
		out.append(
			QStringLiteral("- Observations: ") + QString::number(session.m_observations.size())
		);
		if (session.m_hasGit)
		{
			out.append(
				QStringLiteral("- Starting revision: `") + session.m_git.m_revision +
				QStringLiteral("`") +
				(session.m_git.m_dirty ? QStringLiteral(" (working tree modified)") : QString())
			);
		}
		out.append(QString());
		out.append(QStringLiteral("## Observations"));
		out.append(QString());
		for (const auto& item : session.m_observations)
		{
			out.append(
				QStringLiteral("### ") + item.m_id + QStringLiteral(" — ") + kindLabel(item.m_kind)
			);
			out.append(QString());
			out.append(QStringLiteral("- Captured: ") + formatTime(item.m_capturedAt));
			if (item.m_hasGit)
			{
				out.append(
					QStringLiteral("- Revision: `") + item.m_git.m_revision + QStringLiteral("`") +
					(item.m_git.m_dirty ? QStringLiteral(" (working tree modified)") : QString())
				);
			}
			for (const auto& shot : item.m_screenshots)
			{
				if (!item.m_audioPath.isEmpty())
				{
					out.append(QString());
					out.append(
						kindLabel(shot.m_kind) + QStringLiteral(" · ") +
						formatTime(shot.m_capturedAt)
					);
				}
				if (shot.m_status == QStringLiteral("saved"))
				{
					out.append(QString());
					out.append(
						QStringLiteral("![") + kindLabel(shot.m_kind) + QLatin1Char(' ') +
						item.m_id + QStringLiteral("](") + shot.m_path + QLatin1Char(')')
					);
					if (!shot.m_originalPath.isEmpty())
					{
						out.append(QString());
						out.append(
							QStringLiteral("[Unedited original](") + shot.m_originalPath +
							QLatin1Char(')')
						);
					}
					if (!shot.m_strokesPath.isEmpty())
					{
						out.append(QString());
						out.append(
							QStringLiteral("[Stroke sidecar](") + shot.m_strokesPath +
							QLatin1Char(')')
						);
					}
				}
				else if (shot.m_status == QStringLiteral("failed"))
				{
					out.append(QString());
					out.append(
						QStringLiteral("Screenshot unavailable: ") + singleLine(shot.m_error)
					);
				}
				else if (shot.m_status == QStringLiteral("pending"))
				{
					out.append(QString());
					out.append(QStringLiteral("Screenshot pending."));
				}
			}
			if (!item.m_audioPath.isEmpty() && item.m_recordingStatus == QStringLiteral("saved"))
			{
				if (item.m_audioSegments.size() > 1)
				{
					int number = 1;
					for (const auto& segment : item.m_audioSegments)
					{
						if (!segment.m_path.isEmpty())
						{
							out.append(QString());
							out.append(
								QStringLiteral("[Original audio segment ") +
								QString::number(number++) + QStringLiteral("](") + segment.m_path +
								QLatin1Char(')')
							);
						}
					}
				}
				else
				{
					out.append(QString());
					out.append(
						QStringLiteral("[Original audio](") + item.m_audioPath + QLatin1Char(')')
					);
				}
			}
			const QString transcript =
				item.m_hasEditedTranscript ? item.m_editedTranscript : item.m_transcript;
			if (item.m_transcriptStatus == QStringLiteral("saved"))
			{
				out.append(QString());
				out.append(
					QStringLiteral("**Dictation (") +
					singleLine(
						item.m_language.isEmpty() ? QStringLiteral("unknown language")
												  : item.m_language
					) +
					QStringLiteral(")**")
				);
				out.append(QString());
				if (!transcript.trimmed().isEmpty())
				{
					appendQuoted(out, transcript);
				}
				else
				{
					out.append(QStringLiteral("No speech detected."));
				}
			}
			else if (item.m_transcriptStatus == QStringLiteral("failed"))
			{
				out.append(QString());
				out.append(
					QStringLiteral("Transcription failed: ") + singleLine(item.m_transcriptError)
				);
			}
			else if (item.m_transcriptStatus != QStringLiteral("none") &&
					 !item.m_transcriptStatus.isEmpty())
			{
				out.append(QString());
				out.append(
					QStringLiteral("Transcription: ") + item.m_transcriptStatus + QLatin1Char('.')
				);
			}
			if (item.m_recordingStatus == QStringLiteral("failed") ||
				item.m_recordingStatus == QStringLiteral("interrupted"))
			{
				out.append(QString());
				out.append(
					QStringLiteral("Recording ") + item.m_recordingStatus + QStringLiteral(": ") +
					singleLine(item.m_recordingError)
				);
				if (item.m_audioAvailable)
				{
					out.append(
						QStringLiteral("[Potentially incomplete audio](") + item.m_audioPath +
						QLatin1Char(')')
					);
				}
			}
			if (item.m_structuredBug)
			{
				if (!item.m_title.isEmpty())
				{
					out.append(QString());
					out.append(QStringLiteral("**Title:** ") + singleLine(item.m_title));
				}
				if (!item.m_comments.isEmpty())
				{
					out.append(QString());
					out.append(QStringLiteral("**Comments:**"));
					out.append(QString());
					appendQuoted(out, item.m_comments);
				}
				if (!item.m_bugDetails.isEmpty())
				{
					out.append(QString());
					if (!item.m_bugDetails.m_severity.isEmpty())
					{
						out.append(
							QStringLiteral("**Severity:** ") +
							singleLine(item.m_bugDetails.m_severity)
						);
					}
					if (!item.m_bugDetails.m_system.isEmpty())
					{
						out.append(
							QStringLiteral("**System:** ") + singleLine(item.m_bugDetails.m_system)
						);
					}
					if (!item.m_bugDetails.m_steps.isEmpty())
					{
						out.append(QString());
						out.append(QStringLiteral("**Steps:**"));
						out.append(QString());
						appendQuoted(out, item.m_bugDetails.m_steps);
					}
					if (!item.m_bugDetails.m_expected.isEmpty())
					{
						out.append(QString());
						out.append(QStringLiteral("**Expected:**"));
						out.append(QString());
						appendQuoted(out, item.m_bugDetails.m_expected);
					}
					if (!item.m_bugDetails.m_actual.isEmpty())
					{
						out.append(QString());
						out.append(QStringLiteral("**Actual:**"));
						out.append(QString());
						appendQuoted(out, item.m_bugDetails.m_actual);
					}
				}
				for (const auto& take : item.m_takes)
				{
					out.append(QString());
					out.append(
						QStringLiteral("**Bug dictation — ") + take.m_fieldId +
						QStringLiteral(" (") + take.m_status + QStringLiteral(")**")
					);
					if (!take.m_transcript.isEmpty())
					{
						out.append(QString());
						appendQuoted(out, take.m_transcript);
					}
					if (!take.m_error.isEmpty())
					{
						out.append(QString());
						out.append(QStringLiteral("Dictation error: ") + singleLine(take.m_error));
					}
					if (take.m_audioAvailable && !take.m_audioPath.isEmpty())
					{
						out.append(QString());
						out.append(
							QStringLiteral("[Dictation audio](") + take.m_audioPath +
							QLatin1Char(')')
						);
					}
				}
			}
			out.append(QString());
			out.append(QStringLiteral("---"));
			out.append(QString());
		}
		return out.join(QLatin1Char('\n')) + QLatin1Char('\n');
	}

	QByteArray ReportExporter::renderJsonLines(
		const SessionState& session, const QVector<QJsonObject>& rawObservations
	)
	{
		QByteArray result;
		if (!rawObservations.isEmpty())
		{
			for (const auto& observation : rawObservations)
			{
				result += QJsonDocument(observation).toJson(QJsonDocument::Compact);
				result += '\n';
			}
			return result;
		}
		for (const auto& observation : session.m_observations)
		{
			result += QJsonDocument(observation.toJson()).toJson(QJsonDocument::Compact);
			result += '\n';
		}
		return result;
	}

	bool ReportExporter::exportSession(
		const SessionState& session,
		const QString& directory,
		const QVector<QJsonObject>& rawObservations,
		QString* error
	) const
	{
		if (!QDir().mkpath(directory))
		{
			if (error)
			{
				*error = QStringLiteral("Cannot create export directory");
			}
			return false;
		}
		const QString reportPath = QDir(directory).absoluteFilePath(QStringLiteral("REPORT.md"));
		if (!writeAtomically(reportPath, renderMarkdown(session).toUtf8(), m_writer, error))
		{
			return false;
		}
		const QString jsonlPath =
			QDir(directory).absoluteFilePath(QStringLiteral("observations.jsonl"));
		return writeAtomically(
			jsonlPath, renderJsonLines(session, rawObservations), m_writer, error
		);
	}
} // namespace deck
