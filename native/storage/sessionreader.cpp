#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QRegularExpression>
#include <algorithm>

#include "sessionreader.hpp"

namespace deck
{
	namespace
	{
		bool safePath(const QString& base, const QString& relative)
		{
			if (relative.isEmpty())
			{
				return true;
			}
			if (QDir::isAbsolutePath(relative) || relative.startsWith(QLatin1Char('/')) ||
				relative.startsWith(QLatin1Char('\\')) ||
				QRegularExpression(QStringLiteral("^[A-Za-z]:")).match(relative).hasMatch())
			{
				return false;
			}
			const QStringList parts = relative.split(QRegularExpression(QStringLiteral("[/\\\\]")));
			for (const QString& part : parts)
			{
				if (part == QStringLiteral(".."))
				{
					return false;
				}
			}
			const QString cleanedBase = QDir(base).absolutePath();
			const QString resolved = QDir::cleanPath(QDir(cleanedBase).absoluteFilePath(relative));
			const QString prefix = cleanedBase.endsWith(QLatin1Char('/'))
				? cleanedBase
				: cleanedBase + QLatin1Char('/');
			return resolved == cleanedBase || resolved.startsWith(prefix, Qt::CaseInsensitive);
		}

		bool validateObservationPaths(const QString& base, const Observation& observation)
		{
			for (const auto& shot : observation.m_screenshots)
			{
				if (!safePath(base, shot.m_path) || !safePath(base, shot.m_originalPath) ||
					!safePath(base, shot.m_strokesPath))
				{
					return false;
				}
			}
			if (!safePath(base, observation.m_audioPath))
			{
				return false;
			}
			for (const auto& segment : observation.m_audioSegments)
			{
				if (!safePath(base, segment.m_path))
				{
					return false;
				}
			}
			for (const auto& take : observation.m_takes)
			{
				if (!safePath(base, take.m_audioPath))
				{
					return false;
				}
			}
			return true;
		}
	} // namespace

	bool
	SessionReader::isSafeRelativePath(const QString& sessionDirectory, const QString& relativePath)
	{
		return safePath(sessionDirectory, relativePath);
	}

	std::optional<ReadSession> SessionReader::readSession(const QString& directory, QString* error)
	{
		const QDir base(directory);
		QFile file(base.filePath(QStringLiteral("session.json")));
		if (!file.open(QIODevice::ReadOnly))
		{
			if (error)
			{
				*error = QStringLiteral("Cannot read session.json");
			}
			return std::nullopt;
		}
		const QByteArray bytes = file.readAll();
		file.close();
		QJsonParseError parseError;
		const QJsonDocument document = QJsonDocument::fromJson(bytes, &parseError);
		if (parseError.error != QJsonParseError::NoError || !document.isObject())
		{
			if (error)
			{
				*error = QStringLiteral("Invalid session.json");
			}
			return std::nullopt;
		}
		const QJsonObject object = document.object();
		const QJsonValue schemaValue = object.value(QLatin1String("schema"));
		int schema = 1;
		if (!schemaValue.isUndefined())
		{
			if (!schemaValue.isDouble())
			{
				if (error)
				{
					*error = QStringLiteral("Unsupported session schema");
				}
				return std::nullopt;
			}
			schema = schemaValue.toInt();
		}
		if (schema != 1 && schema != 2 && schema != 3)
		{
			if (error)
			{
				*error = QStringLiteral("Unsupported session schema version");
			}
			return std::nullopt;
		}
		const QJsonValue observationsValue = object.value(QLatin1String("observations"));
		if (!observationsValue.isArray())
		{
			if (error)
			{
				*error = QStringLiteral("Session observations must be an array");
			}
			return std::nullopt;
		}
		ReadSession result;
		result.m_schema = schema;
		result.m_readOnly = schema != 3;
		if (schema == 3)
		{
			result.m_state = SessionState::fromJson(object);
		}
		else
		{
			SessionState& state = result.m_state;
			state.m_schema = schema;
			state.m_project = object.value(QLatin1String("project")).toString();
			state.m_id = object.value(QLatin1String("id")).toString();
			state.m_label = object.value(QLatin1String("label")).toString();
			state.m_startedAt = object.value(QLatin1String("startedAt")).toString();
			state.m_endedAt = object.value(QLatin1String("endedAt")).toString();
			state.m_status =
				sessionStatusFromName(object.value(QLatin1String("status")).toString());
			if (object.value(QLatin1String("git")).isObject())
			{
				state.m_git = GitSnapshot::fromJson(object.value(QLatin1String("git")).toObject());
				state.m_hasGit = true;
				state.m_gitStatus = QStringLiteral("saved");
			}
			else
			{
				state.m_gitStatus = QStringLiteral("unavailable");
			}
			int observationNumber = 1;
			for (const auto& item : observationsValue.toArray())
			{
				if (!item.isObject())
				{
					continue;
				}
				const QJsonObject observationObject = item.toObject();
				Observation observation = Observation::fromJson(observationObject);
				if (observation.m_id.isEmpty())
				{
					observation.m_id =
						QStringLiteral("%1").arg(observationNumber, 3, 10, QLatin1Char('0'));
				}
				observation.m_sequence = observationNumber++;
				if (schema == 1 && observationObject.contains(QLatin1String("screenshot")))
				{
					ScreenshotRecord shot;
					shot.m_id = QStringLiteral("legacy-") + observation.m_id;
					shot.m_kind = observation.m_kind;
					shot.m_capturedAt = observation.m_capturedAt;
					shot.m_path = observationObject.value(QLatin1String("screenshot")).toString();
					shot.m_status = observationObject.contains(QLatin1String("screenshotStatus"))
						? observationObject.value(QLatin1String("screenshotStatus")).toString()
						: QStringLiteral("pending");
					shot.m_error =
						observationObject.value(QLatin1String("screenshotError")).toString();
					observation.m_screenshots = {shot};
				}
				if (observation.m_gitStatus.isEmpty())
				{
					observation.m_gitStatus = observation.m_hasGit ? QStringLiteral("saved")
																   : QStringLiteral("unavailable");
				}
				state.m_observations.append(observation);
			}
		}
		for (const auto& observation : result.m_state.m_observations)
		{
			if (!validateObservationPaths(base.absolutePath(), observation))
			{
				if (error)
				{
					*error = QStringLiteral("Unsafe attachment path in session");
				}
				return std::nullopt;
			}
		}
		for (const auto& draft : result.m_state.m_drafts)
		{
			if (!safePath(base.absolutePath(), draft.m_capture.m_path) ||
				!safePath(base.absolutePath(), draft.m_capture.m_originalPath) ||
				!safePath(base.absolutePath(), draft.m_capture.m_strokesPath))
			{
				if (error)
				{
					*error = QStringLiteral("Unsafe draft attachment path in session");
				}
				return std::nullopt;
			}
			for (const auto& take : draft.m_takes)
			{
				if (!safePath(base.absolutePath(), take.m_audioPath))
				{
					if (error)
					{
						*error = QStringLiteral("Unsafe draft audio path in session");
					}
					return std::nullopt;
				}
			}
		}
		for (const auto& item : observationsValue.toArray())
		{
			if (item.isObject())
			{
				result.m_observationsJson.append(item.toObject());
			}
		}
		return result;
	}

	QVector<ReadSession> SessionReader::readAll(const QString& root, QStringList* skipped)
	{
		QVector<ReadSession> sessions;
		QDirIterator iterator(
			root,
			QStringList{QStringLiteral("session.json")},
			QDir::Files,
			QDirIterator::Subdirectories
		);
		while (iterator.hasNext())
		{
			const QString filePath = iterator.next();
			const QString directory = QFileInfo(filePath).absolutePath();
			QString error;
			const auto session = readSession(directory, &error);
			if (session)
			{
				sessions.append(*session);
			}
			else if (skipped)
			{
				skipped->append(directory + QStringLiteral(": ") + error);
			}
		}
		std::sort(
			sessions.begin(),
			sessions.end(),
			[](const ReadSession& left, const ReadSession& right)
			{
				if (left.m_state.m_startedAt != right.m_state.m_startedAt)
				{
					return left.m_state.m_startedAt > right.m_state.m_startedAt;
				}
				return left.m_state.key() < right.m_state.key();
			}
		);
		return sessions;
	}
} // namespace deck
