#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QUuid>

#include "speechsetup.hpp"
#include "workeradapter.hpp"

namespace deck
{
	namespace
	{
		constexpr int c_maxLogLines = 40;
		constexpr int c_maxLogLineChars = 600;
		constexpr qint64 c_maxProbeStdout = 64 * 1024;
		constexpr qint64 c_maxProbeStderr = 4096;
		constexpr qint64 c_downloadTimeoutMs = 30 * 60 * 1000;
		constexpr qint64 c_diskMarginBytes = 16 * 1024 * 1024;

		bool safeRelativePath(const QString& path)
		{
			if (path.isEmpty() || QDir::isAbsolutePath(path) || path.contains(QLatin1Char(':')))
			{
				return false;
			}
			const QStringList parts = path.split(QLatin1Char('/'));
			for (const QString& part : parts)
			{
				if (part.isEmpty() || part == QStringLiteral(".") || part == QStringLiteral(".."))
				{
					return false;
				}
			}
			return true;
		}

		QString sha256File(const QString& path, QString* error = nullptr)
		{
			QFile file(path);
			if (!file.open(QIODevice::ReadOnly))
			{
				if (error)
				{
					*error = file.errorString();
				}
				return QString();
			}
			QCryptographicHash hash(QCryptographicHash::Sha256);
			while (!file.atEnd())
			{
				const QByteArray chunk = file.read(1024 * 1024);
				if (chunk.isEmpty() && file.error() != QFileDevice::NoError)
				{
					if (error)
					{
						*error = file.errorString();
					}
					return QString();
				}
				hash.addData(chunk);
			}
			return QString::fromLatin1(hash.result().toHex());
		}

		QString humanBytes(qint64 bytes)
		{
			if (bytes >= 1024LL * 1024LL * 1024LL)
			{
				return QStringLiteral("%1 GB").arg(
					QString::number(bytes / (1024.0 * 1024.0 * 1024.0), 'f', 2)
				);
			}
			if (bytes >= 1024LL * 1024LL)
			{
				return QStringLiteral("%1 MB").arg(
					QString::number(bytes / (1024.0 * 1024.0), 'f', 1)
				);
			}
			if (bytes >= 1024LL)
			{
				return QStringLiteral("%1 KB").arg(QString::number(bytes / 1024.0, 'f', 1));
			}
			return QStringLiteral("%1 bytes").arg(bytes);
		}

		QStringList splitLines(const QByteArray& data)
		{
			QStringList lines;
			for (const QByteArray& raw : data.split('\n'))
			{
				QByteArray line = raw;
				if (line.endsWith('\r'))
				{
					line.chop(1);
				}
				if (!line.trimmed().isEmpty())
				{
					lines.append(QString::fromUtf8(line));
				}
			}
			return lines;
		}

		QString hfCacheSnapshotDirectory(const SpeechModelEntry& entry)
		{
			QString hub = qEnvironmentVariable("HF_HUB_CACHE").trimmed();
			if (hub.isEmpty())
			{
				const QString hfHome = qEnvironmentVariable("HF_HOME").trimmed();
				if (!hfHome.isEmpty())
				{
					hub = QDir(hfHome).filePath(QStringLiteral("hub"));
				}
				else
				{
					hub = QDir::home().filePath(QStringLiteral(".cache/huggingface/hub"));
				}
			}
			if (entry.m_repository.isEmpty() || entry.m_revision.isEmpty())
			{
				return QString();
			}
			QString repository = entry.m_repository;
			repository.replace(QLatin1Char('/'), QStringLiteral("--"));
			return QDir(hub).filePath(
				QStringLiteral("models--") + repository + QStringLiteral("/snapshots/") +
				entry.m_revision
			);
		}
	} // namespace

	QString SpeechModelStatus::stateName() const
	{
		switch (m_state)
		{
		case State::Missing:
			return QStringLiteral("missing");
		case State::Incomplete:
			return QStringLiteral("incomplete");
		case State::Present:
			return QStringLiteral("present");
		case State::Invalid:
			return QStringLiteral("invalid");
		case State::Unknown:
		default:
			return QStringLiteral("unknown");
		}
	}

	SpeechModelManager::SpeechModelManager(
		const QString& cacheRoot, const QString& manifestPath, QObject* parent
	)
		: QObject(parent), m_cacheRoot(QDir::cleanPath(cacheRoot)), m_manifestPath(manifestPath)
	{
		m_network = new QNetworkAccessManager(this);
		m_timeout = new QTimer(this);
		m_timeout->setSingleShot(true);
		connect(
			m_timeout,
			&QTimer::timeout,
			this,
			[this]()
			{
				failInstall(QStringLiteral("Model download timed out"));
			}
		);
		QString error;
		reloadCatalog(&error);
	}

	SpeechModelManager::~SpeechModelManager()
	{
		cancel();
	}

	QString SpeechModelManager::defaultManifestPath(const QString& applicationDirectory)
	{
		const QString overridePath = qEnvironmentVariable("PLAYTEST_MODEL_MANIFEST").trimmed();
		if (!overridePath.isEmpty())
		{
			return QDir::cleanPath(overridePath);
		}
		return SpeechRuntimeResolver::defaultModelManifestPath(applicationDirectory);
	}

	QString SpeechModelManager::defaultCacheRoot()
	{
		const QString overridePath = qEnvironmentVariable("PLAYTEST_MODEL_CACHE").trimmed();
		if (!overridePath.isEmpty())
		{
			return QDir::cleanPath(overridePath);
		}
		const QString location =
			QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
		if (!location.isEmpty())
		{
			return QDir(location).absoluteFilePath(QStringLiteral("models"));
		}
		return QDir::home().absoluteFilePath(QStringLiteral(".local/share/PlaytestDeck/models"));
	}

	bool SpeechModelManager::reloadCatalog(QString* error)
	{
		m_models.clear();
		QFile file(m_manifestPath);
		if (!file.open(QIODevice::ReadOnly))
		{
			if (error)
			{
				*error = QStringLiteral("Cannot read model manifest: ") + file.errorString();
			}
			return false;
		}
		QJsonParseError parseError;
		const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
		if (parseError.error != QJsonParseError::NoError || !document.isObject())
		{
			if (error)
			{
				*error = QStringLiteral("Model manifest is malformed: ") + parseError.errorString();
			}
			return false;
		}
		const QJsonObject root = document.object();
		if (root.value(QLatin1String("format")).toString() !=
				QStringLiteral("playtest-deck-model-manifest") ||
			root.value(QLatin1String("version")).toInt() < 1)
		{
			if (error)
			{
				*error = QStringLiteral("Model manifest format or version is not supported");
			}
			return false;
		}
		const QRegularExpression shaPattern(QStringLiteral("^[0-9a-fA-F]{64}$"));
		for (const QJsonValue& modelValue : root.value(QLatin1String("models")).toArray())
		{
			if (!modelValue.isObject())
			{
				if (error)
				{
					*error = QStringLiteral("Model manifest entry is not an object");
				}
				return false;
			}
			const QJsonObject object = modelValue.toObject();
			SpeechModelEntry entry;
			entry.m_id = object.value(QLatin1String("id")).toString().trimmed();
			entry.m_displayName = object.value(QLatin1String("displayName")).toString(entry.m_id);
			entry.m_description = object.value(QLatin1String("description")).toString();
			entry.m_revision = object.value(QLatin1String("revision")).toString().trimmed();
			entry.m_repository = object.value(QLatin1String("repository")).toString().trimmed();
			entry.m_downloadBytes =
				static_cast<qint64>(object.value(QLatin1String("downloadBytes")).toDouble());
			entry.m_storageBytes =
				static_cast<qint64>(object.value(QLatin1String("storageBytes")).toDouble());
			if (entry.m_id.isEmpty() || entry.m_revision.isEmpty())
			{
				if (error)
				{
					*error = QStringLiteral("Model manifest entry is missing id or revision");
				}
				return false;
			}
			qint64 sum = 0;
			for (const QJsonValue& fileValue : object.value(QLatin1String("files")).toArray())
			{
				if (!fileValue.isObject())
				{
					if (error)
					{
						*error = QStringLiteral("Model manifest file entry is malformed");
					}
					return false;
				}
				const QJsonObject fileObject = fileValue.toObject();
				SpeechModelFile modelFile;
				modelFile.m_path = fileObject.value(QLatin1String("path")).toString();
				modelFile.m_url = fileObject.value(QLatin1String("url")).toString();
				modelFile.m_size =
					static_cast<qint64>(fileObject.value(QLatin1String("size")).toDouble());
				modelFile.m_sha256 = fileObject.value(QLatin1String("sha256")).toString();
				if (!safeRelativePath(modelFile.m_path) || modelFile.m_url.isEmpty() ||
					modelFile.m_size <= 0 || !shaPattern.match(modelFile.m_sha256).hasMatch())
				{
					if (error)
					{
						*error = QStringLiteral("Model manifest file entry is invalid: ") +
							modelFile.m_path;
					}
					return false;
				}
				modelFile.m_sha256 = modelFile.m_sha256.toLower();
				sum += modelFile.m_size;
				entry.m_files.append(modelFile);
			}
			if (entry.m_files.isEmpty())
			{
				if (error)
				{
					*error = QStringLiteral("Model manifest entry has no files: ") + entry.m_id;
				}
				return false;
			}
			if (entry.m_downloadBytes <= 0)
			{
				entry.m_downloadBytes = sum;
			}
			if (entry.m_storageBytes <= 0)
			{
				entry.m_storageBytes = sum;
			}
			m_models.append(entry);
		}
		if (m_models.isEmpty())
		{
			if (error)
			{
				*error = QStringLiteral("Model manifest lists no supported models");
			}
			return false;
		}
		return true;
	}

	const QVector<SpeechModelEntry>& SpeechModelManager::models() const
	{
		return m_models;
	}

	std::optional<SpeechModelEntry> SpeechModelManager::model(const QString& id) const
	{
		for (const auto& entry : m_models)
		{
			if (entry.m_id == id)
			{
				return entry;
			}
		}
		return std::nullopt;
	}

	QString SpeechModelManager::cacheRoot() const
	{
		return m_cacheRoot;
	}

	QString SpeechModelManager::manifestPath() const
	{
		return m_manifestPath;
	}

	QStringList SpeechModelManager::candidateDirectories(const SpeechModelEntry& entry) const
	{
		QStringList directories;
		const QString primary =
			QDir(m_cacheRoot).filePath(entry.m_id + QLatin1Char('-') + entry.m_revision);
		directories.append(primary);
		directories.append(QDir(m_cacheRoot).filePath(entry.m_id));
		const QString hfDirectory = hfCacheSnapshotDirectory(entry);
		if (!hfDirectory.isEmpty())
		{
			directories.append(hfDirectory);
		}
		directories.removeDuplicates();
		return directories;
	}

	SpeechModelStatus SpeechModelManager::status(const QString& modelId) const
	{
		SpeechModelStatus result;
		result.m_modelId = modelId;
		const auto entry = model(modelId);
		if (!entry)
		{
			result.m_state = SpeechModelStatus::State::Unknown;
			result.m_error = QStringLiteral("Model is not listed in the supported model manifest");
			return result;
		}
		result.m_revision = entry->m_revision;
		const QString primary = candidateDirectories(*entry).first();
		SpeechModelStatus best;
		best.m_modelId = modelId;
		best.m_revision = entry->m_revision;
		best.m_state = SpeechModelStatus::State::Missing;
		best.m_error = QStringLiteral("Model files are not present");
		for (const QString& directory : candidateDirectories(*entry))
		{
			const QDir root(directory);
			if (!root.exists())
			{
				continue;
			}
			bool allPresent = true;
			qint64 bytesOnDisk = 0;
			QString conditionError;
			SpeechModelStatus::State condition = SpeechModelStatus::State::Present;
			for (const auto& file : entry->m_files)
			{
				const QFileInfo info(root.filePath(file.m_path));
				if (!info.exists() || !info.isFile())
				{
					allPresent = false;
					condition = SpeechModelStatus::State::Incomplete;
					conditionError = QStringLiteral("Missing model file: ") + file.m_path;
					break;
				}
				bytesOnDisk += info.size();
				if (info.size() != file.m_size)
				{
					condition = SpeechModelStatus::State::Invalid;
					conditionError = QStringLiteral("Model file size mismatch: ") + file.m_path;
				}
			}
			if (condition == SpeechModelStatus::State::Present)
			{
				result.m_state = SpeechModelStatus::State::Present;
				result.m_directory = directory;
				result.m_bytesOnDisk = bytesOnDisk;
				result.m_reusedCache = directory != primary;
				result.m_error.clear();
				return result;
			}
			if (best.m_state == SpeechModelStatus::State::Missing ||
				condition == SpeechModelStatus::State::Invalid)
			{
				best = result;
				best.m_state = condition;
				best.m_directory = directory;
				best.m_bytesOnDisk = bytesOnDisk;
				best.m_error = conditionError;
			}
			Q_UNUSED(allPresent);
		}
		return best;
	}

	bool SpeechModelManager::verifyDirectory(
		const SpeechModelEntry& entry, const QString& directory, QString* error
	) const
	{
		const QDir root(directory);
		for (const auto& file : entry.m_files)
		{
			const QString path = root.filePath(file.m_path);
			const QFileInfo info(path);
			if (!info.exists() || !info.isFile())
			{
				if (error)
				{
					*error = QStringLiteral("Missing model file: ") + file.m_path;
				}
				return false;
			}
			if (info.size() != file.m_size)
			{
				if (error)
				{
					*error = QStringLiteral("Model file size mismatch: ") + file.m_path;
				}
				return false;
			}
			QString hashError;
			const QString digest = sha256File(path, &hashError);
			if (digest.isEmpty())
			{
				if (error)
				{
					*error =
						QStringLiteral("Cannot read model file %1: %2").arg(file.m_path, hashError);
				}
				return false;
			}
			if (digest.compare(file.m_sha256, Qt::CaseInsensitive) != 0)
			{
				if (error)
				{
					*error = QStringLiteral("Checksum mismatch for model file: ") + file.m_path;
				}
				return false;
			}
		}
		return true;
	}

	bool SpeechModelManager::verifyModel(const QString& modelId, QString* error) const
	{
		const auto entry = model(modelId);
		if (!entry)
		{
			if (error)
			{
				*error = QStringLiteral("Model is not listed in the supported model manifest");
			}
			return false;
		}
		const SpeechModelStatus current = status(modelId);
		const QString directory = !current.m_directory.isEmpty()
			? current.m_directory
			: candidateDirectories(*entry).first();
		if (!QDir(directory).exists())
		{
			if (error)
			{
				*error = QStringLiteral("Model files are not present");
			}
			return false;
		}
		return verifyDirectory(*entry, directory, error);
	}

	bool SpeechModelManager::activatePreparedDirectory(
		const QString& stage, const QString& target, QString* error
	)
	{
		const QString parent = QFileInfo(target).absolutePath();
		QDir().mkpath(parent);
		QString backup;
		if (QDir(target).exists())
		{
			backup = QDir(parent).filePath(
				QStringLiteral(".previous-") + QFileInfo(target).fileName() + QLatin1Char('-') +
				QUuid::createUuid().toString(QUuid::WithoutBraces)
			);
			if (!QDir().rename(target, backup))
			{
				if (error)
				{
					*error = QStringLiteral("Could not move the previous model aside");
				}
				return false;
			}
		}
		if (!QDir().rename(stage, target))
		{
			if (!backup.isEmpty() && QDir(backup).exists())
			{
				QDir().rename(backup, target);
			}
			if (error)
			{
				*error = QStringLiteral("Could not activate the prepared model directory");
			}
			return false;
		}
		if (!backup.isEmpty())
		{
			QDir(backup).removeRecursively();
		}
		return true;
	}

	bool SpeechModelManager::importLocalFolder(
		const QString& modelId, const QString& sourceFolder, QString* error
	)
	{
		const auto entry = model(modelId);
		if (!entry)
		{
			if (error)
			{
				*error = QStringLiteral("Model is not listed in the supported model manifest");
			}
			return false;
		}
		if (m_installing)
		{
			if (error)
			{
				*error = QStringLiteral("An installation is already in progress");
			}
			return false;
		}
		QString verifyError;
		if (!verifyDirectory(*entry, sourceFolder, &verifyError))
		{
			if (error)
			{
				*error = QStringLiteral("Local model folder is invalid: ") + verifyError;
			}
			return false;
		}
		QDir().mkpath(m_cacheRoot);
		const QString stage =
			QDir(m_cacheRoot)
				.filePath(
					QStringLiteral(".staging-import-") + modelId + QLatin1Char('-') +
					QUuid::createUuid().toString(QUuid::WithoutBraces)
				);
		QDir stageDir(stage);
		if (!stageDir.mkpath(QStringLiteral(".")))
		{
			if (error)
			{
				*error = QStringLiteral("Could not create a model staging directory");
			}
			return false;
		}
		for (const auto& file : entry->m_files)
		{
			const QString destination = stageDir.filePath(file.m_path);
			QDir().mkpath(QFileInfo(destination).absolutePath());
			if (!QFile::copy(QDir(sourceFolder).filePath(file.m_path), destination))
			{
				stageDir.removeRecursively();
				if (error)
				{
					*error = QStringLiteral("Could not copy model file: ") + file.m_path;
				}
				return false;
			}
		}
		QString activationError;
		const QString target =
			QDir(m_cacheRoot).filePath(entry->m_id + QLatin1Char('-') + entry->m_revision);
		if (!activatePreparedDirectory(stage, target, &activationError))
		{
			stageDir.removeRecursively();
			if (error)
			{
				*error = activationError;
			}
			return false;
		}
		emit modelChanged();
		return true;
	}

	void SpeechModelManager::install(
		const QString& modelId, std::function<void(bool, const QString&)> done
	)
	{
		if (m_installing)
		{
			if (done)
			{
				done(false, QStringLiteral("An installation is already in progress"));
			}
			return;
		}
		const auto entry = model(modelId);
		if (!entry)
		{
			emit installFinished(
				false, QStringLiteral("Model is not listed in the supported model manifest")
			);
			if (done)
			{
				done(false, QStringLiteral("Model is not listed in the supported model manifest"));
			}
			return;
		}
		QString existing = m_cacheRoot;
		while (!QDir(existing).exists())
		{
			const QString parent = QFileInfo(existing).absolutePath();
			if (parent == existing)
			{
				break;
			}
			existing = parent;
		}
		const QStorageInfo storage(existing);
		if (storage.isValid() && storage.isReady() &&
			storage.bytesAvailable() < entry->m_downloadBytes + c_diskMarginBytes)
		{
			const QString message = QStringLiteral("Not enough disk space: need %1, available %2")
										.arg(
											humanBytes(entry->m_downloadBytes + c_diskMarginBytes),
											humanBytes(storage.bytesAvailable())
										);
			m_installing = true;
			m_done = std::move(done);
			failInstall(message);
			return;
		}
		QDir().mkpath(m_cacheRoot);
		m_installing = true;
		m_cancelled = false;
		m_failed = false;
		m_done = std::move(done);
		m_installModelId = modelId;
		m_stageDirectory =
			QDir(m_cacheRoot)
				.filePath(
					QStringLiteral(".staging-") + modelId + QLatin1Char('-') + entry->m_revision +
					QLatin1Char('-') + QUuid::createUuid().toString(QUuid::WithoutBraces)
				);
		if (!QDir().mkpath(m_stageDirectory))
		{
			failInstall(QStringLiteral("Could not create a model staging directory"));
			return;
		}
		m_fileIndex = 0;
		m_totalBytes = 0;
		for (const auto& file : entry->m_files)
		{
			m_totalBytes += file.m_size;
		}
		m_bytesReceived = 0;
		emit installProgress(0, m_totalBytes);
		emit installStage(QStringLiteral("Preparing download"));
		QTimer::singleShot(0, this, &SpeechModelManager::startNextFile);
	}

	void SpeechModelManager::cancel()
	{
		if (!m_installing)
		{
			return;
		}
		m_cancelled = true;
		m_timeout->stop();
		if (m_reply)
		{
			QNetworkReply* reply = m_reply;
			m_reply = nullptr;
			reply->disconnect(this);
			reply->abort();
			reply->deleteLater();
		}
		failInstall(QStringLiteral("Install cancelled"));
	}

	bool SpeechModelManager::isInstalling() const
	{
		return m_installing;
	}

	void SpeechModelManager::cleanupStaging()
	{
		if (m_reply)
		{
			QNetworkReply* reply = m_reply;
			m_reply = nullptr;
			reply->disconnect(this);
			reply->abort();
			reply->deleteLater();
		}
		m_timeout->stop();
		delete m_hasher;
		m_hasher = nullptr;
		if (m_file)
		{
			m_file->cancelWriting();
			delete m_file;
			m_file = nullptr;
		}
		if (!m_stageDirectory.isEmpty() && QDir(m_stageDirectory).exists())
		{
			QDir(m_stageDirectory).removeRecursively();
		}
		m_stageDirectory.clear();
	}

	void SpeechModelManager::failInstall(const QString& error)
	{
		if (!m_installing)
		{
			return;
		}
		m_installing = false;
		m_failed = true;
		cleanupStaging();
		auto done = std::move(m_done);
		m_done = nullptr;
		emit installFinished(false, error);
		if (done)
		{
			done(false, error);
		}
	}

	void SpeechModelManager::startNextFile()
	{
		if (!m_installing)
		{
			return;
		}
		const auto entry = model(m_installModelId);
		if (!entry || m_fileIndex >= entry->m_files.size())
		{
			completeInstall();
			return;
		}
		const SpeechModelFile& file = entry->m_files.at(m_fileIndex);
		const QString destination = QDir(m_stageDirectory).filePath(file.m_path);
		QDir().mkpath(QFileInfo(destination).absolutePath());
		delete m_hasher;
		m_hasher = new QCryptographicHash(QCryptographicHash::Sha256);
		m_currentFileBytes = 0;
		m_file = new QSaveFile(destination);
		if (!m_file->open(QIODevice::WriteOnly))
		{
			failInstall(QStringLiteral("Could not open a staging file for %1").arg(file.m_path));
			return;
		}
		emit installStage(QStringLiteral("Downloading %1").arg(file.m_path));
		const QUrl url(file.m_url);
		if (url.isLocalFile())
		{
			QFile source(url.toLocalFile());
			if (!source.open(QIODevice::ReadOnly))
			{
				failInstall(QStringLiteral("Could not read model file %1: %2")
								.arg(file.m_path, source.errorString()));
				return;
			}
			const QByteArray bytes = source.readAll();
			appendFileChunk(bytes);
			if (m_file->write(bytes) != bytes.size())
			{
				failInstall(QStringLiteral("Could not write staging file: ") + file.m_path);
				return;
			}
			finishFileDownload(true, QString());
			return;
		}
		if (url.scheme() != QStringLiteral("https") && url.scheme() != QStringLiteral("http"))
		{
			failInstall(QStringLiteral("Unsupported model download URL scheme: ") + url.scheme());
			return;
		}
		QNetworkRequest request(url);
		request.setAttribute(
			QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy
		);
		m_reply = m_network->get(request);
		m_timeout->start(static_cast<int>(c_downloadTimeoutMs));
		connect(
			m_reply,
			&QNetworkReply::readyRead,
			this,
			[this, path = file.m_path]()
			{
				if (!m_reply || !m_file)
				{
					return;
				}
				const QByteArray chunk = m_reply->readAll();
				if (chunk.isEmpty())
				{
					return;
				}
				appendFileChunk(chunk);
				if (m_file->write(chunk) != chunk.size())
				{
					failInstall(QStringLiteral("Could not write staging file: ") + path);
				}
			}
		);
		connect(
			m_reply,
			&QNetworkReply::finished,
			this,
			[this]()
			{
				if (!m_reply)
				{
					return;
				}
				m_timeout->stop();
				const QString label = model(m_installModelId)->m_files.at(m_fileIndex).m_path;
				if (m_cancelled)
				{
					failInstall(QStringLiteral("Install cancelled"));
					return;
				}
				if (m_reply->error() != QNetworkReply::NoError)
				{
					failInstall(QStringLiteral("Download failed for %1: %2")
									.arg(label, m_reply->errorString()));
					return;
				}
				const QByteArray remaining = m_reply->readAll();
				if (!remaining.isEmpty())
				{
					appendFileChunk(remaining);
					if (m_file->write(remaining) != remaining.size())
					{
						failInstall(QStringLiteral("Could not write staging file: ") + label);
						return;
					}
				}
				finishFileDownload(true, QString());
			}
		);
	}

	void SpeechModelManager::beginFileDownload()
	{
		startNextFile();
	}

	void SpeechModelManager::finishFileDownload(bool ok, const QString& error)
	{
		if (!m_installing)
		{
			return;
		}
		if (!ok)
		{
			failInstall(error);
			return;
		}
		const auto entry = model(m_installModelId);
		if (!entry || m_fileIndex >= entry->m_files.size())
		{
			failInstall(QStringLiteral("Model manifest changed during install"));
			return;
		}
		const SpeechModelFile& file = entry->m_files.at(m_fileIndex);
		if (m_currentFileBytes != file.m_size)
		{
			failInstall(QStringLiteral("Downloaded size mismatch for %1: expected %2, got %3")
							.arg(file.m_path)
							.arg(file.m_size)
							.arg(m_currentFileBytes));
			return;
		}
		const QString digest = QString::fromLatin1(m_hasher->result().toHex());
		if (digest.compare(file.m_sha256, Qt::CaseInsensitive) != 0)
		{
			failInstall(QStringLiteral("Checksum mismatch for downloaded file: ") + file.m_path);
			return;
		}
		if (m_file && !m_file->commit())
		{
			failInstall(QStringLiteral("Could not commit staging file: ") + file.m_path);
			return;
		}
		delete m_file;
		m_file = nullptr;
		if (m_reply)
		{
			m_reply->deleteLater();
			m_reply = nullptr;
		}
		++m_fileIndex;
		QTimer::singleShot(0, this, &SpeechModelManager::startNextFile);
	}

	void SpeechModelManager::appendFileChunk(const QByteArray& chunk)
	{
		if (chunk.isEmpty())
		{
			return;
		}
		if (m_hasher)
		{
			m_hasher->addData(chunk);
		}
		m_currentFileBytes += chunk.size();
		m_bytesReceived += chunk.size();
		emit installProgress(m_bytesReceived, m_totalBytes);
	}

	void SpeechModelManager::completeInstall()
	{
		if (!m_installing)
		{
			return;
		}
		const auto entry = model(m_installModelId);
		if (!entry)
		{
			failInstall(QStringLiteral("Model manifest changed during install"));
			return;
		}
		QString error;
		if (!verifyDirectory(*entry, m_stageDirectory, &error))
		{
			failInstall(QStringLiteral("Staged model verification failed: ") + error);
			return;
		}
		const QString target =
			QDir(m_cacheRoot).filePath(entry->m_id + QLatin1Char('-') + entry->m_revision);
		if (!activatePreparedDirectory(m_stageDirectory, target, &error))
		{
			failInstall(QStringLiteral("Could not activate model: ") + error);
			return;
		}
		m_stageDirectory.clear();
		m_installing = false;
		delete m_hasher;
		m_hasher = nullptr;
		emit installProgress(m_totalBytes, m_totalBytes);
		auto done = std::move(m_done);
		m_done = nullptr;
		emit modelChanged();
		emit installFinished(true, QString());
		if (done)
		{
			done(true, QString());
		}
	}

	SpeechSetupController::SpeechSetupController(
		ProjectStore* projects, SpeechModelManager* models, QObject* parent
	)
		: QObject(parent), m_projects(projects), m_models(models)
	{
		m_applicationDirectory = QCoreApplication::applicationDirPath();
		m_workingDirectory = QDir::currentPath();
		connect(
			m_models,
			&SpeechModelManager::installProgress,
			this,
			&SpeechSetupController::installProgress
		);
		refresh();
	}

	SpeechSetupController::~SpeechSetupController()
	{
		if (m_probeProcess)
		{
			m_probeProcess->disconnect(this);
			if (m_probeProcess->state() != QProcess::NotRunning)
			{
				m_probeProcess->kill();
				m_probeProcess->waitForFinished(500);
			}
			m_probeProcess->deleteLater();
		}
	}

	void SpeechSetupController::setApplicationDirectory(const QString& directory)
	{
		m_applicationDirectory = directory;
		refresh();
	}

	void SpeechSetupController::setWorkingDirectory(const QString& directory)
	{
		m_workingDirectory = directory;
		refresh();
	}

	void SpeechSetupController::setFixturePath(const QString& path)
	{
		m_fixturePath = path;
	}

	void SpeechSetupController::setExpectedPhrase(const QString& phrase)
	{
		m_expectedPhrase = phrase;
	}

	void SpeechSetupController::setProbeTimeoutMs(int timeoutMs)
	{
		m_probeTimeoutMs = qMax(100, timeoutMs);
	}

	SpeechSetupController::State SpeechSetupController::state() const
	{
		return m_state;
	}

	QString SpeechSetupController::stateName() const
	{
		switch (m_state)
		{
		case State::WorkerMissing:
			return QStringLiteral("worker-missing");
		case State::RuntimeReadyModelAbsent:
			return QStringLiteral("model-absent");
		case State::Installing:
			return QStringLiteral("installing");
		case State::ModelPresent:
			return QStringLiteral("model-present");
		case State::Verifying:
			return QStringLiteral("verifying");
		case State::Ready:
			return QStringLiteral("ready");
		case State::Failed:
		default:
			return QStringLiteral("failed");
		}
	}

	QString SpeechSetupController::summary() const
	{
		return m_summary;
	}

	QString SpeechSetupController::details() const
	{
		return m_details;
	}

	QStringList SpeechSetupController::logs() const
	{
		return m_logs;
	}

	SpeechRuntime SpeechSetupController::runtime() const
	{
		return m_runtime;
	}

	SpeechModelStatus SpeechSetupController::modelStatus() const
	{
		return m_modelStatus;
	}

	QString SpeechSetupController::selectedModelId() const
	{
		return m_projects->whisper().m_model;
	}

	std::optional<SpeechModelEntry> SpeechSetupController::selectedModel() const
	{
		return m_models->model(selectedModelId());
	}

	bool SpeechSetupController::canTranscribe() const
	{
		return m_runtime.isValid() && m_modelStatus.m_state == SpeechModelStatus::State::Present &&
			!m_installing;
	}

	QString SpeechSetupController::resolvedModelPath() const
	{
		return m_modelStatus.m_state == SpeechModelStatus::State::Present
			? m_modelStatus.m_directory
			: QString();
	}

	QString SpeechSetupController::modelCacheRoot() const
	{
		return m_models->cacheRoot();
	}

	bool SpeechSetupController::isInstalling() const
	{
		return m_installing || m_models->isInstalling();
	}

	bool SpeechSetupController::isVerifying() const
	{
		return m_verifying;
	}

	QString SpeechSetupController::lastError() const
	{
		return m_state == State::Failed || m_state == State::WorkerMissing ? m_details : QString();
	}

	QString SpeechSetupController::defaultFixturePath() const
	{
		if (!m_fixturePath.isEmpty())
		{
			return m_fixturePath;
		}
		const QString overridePath = qEnvironmentVariable("PLAYTEST_SPEECH_FIXTURE").trimmed();
		if (!overridePath.isEmpty())
		{
			return QDir::cleanPath(overridePath);
		}
		return SpeechRuntimeResolver::defaultSpeechFixturePath(m_applicationDirectory);
	}

	QString SpeechSetupController::runtimeKey() const
	{
		return m_runtime.stateName() + QLatin1Char('|') + m_runtime.m_python + QLatin1Char('|') +
			m_runtime.m_script + QLatin1Char('|') + m_runtime.m_version;
	}

	QString SpeechSetupController::redact(QString text) const
	{
		auto replacePath = [&text](const QString& path, const QString& placeholder)
		{
			if (path.isEmpty())
			{
				return;
			}
			const QString native = QDir::toNativeSeparators(QDir::cleanPath(path));
			const QString slash = QDir::cleanPath(path);
			text.replace(native, placeholder, Qt::CaseInsensitive);
			text.replace(slash, placeholder, Qt::CaseInsensitive);
		};
		replacePath(QDir::homePath(), QStringLiteral("%USERPROFILE%"));
		replacePath(m_applicationDirectory, QStringLiteral("<install>"));
		replacePath(m_workingDirectory, QStringLiteral("<work>"));
		replacePath(m_models->cacheRoot(), QStringLiteral("<models>"));
		replacePath(m_projects->dataDirectory(), QStringLiteral("<data>"));
		return text;
	}

	QString SpeechSetupController::redactedDetails() const
	{
		QStringList lines;
		lines.append(QStringLiteral("State: ") + stateName());
		lines.append(QStringLiteral("Summary: ") + m_summary);
		lines.append(QStringLiteral("Runtime: ") + m_runtime.describe());
		lines.append(QStringLiteral("Runtime discovery: ") + m_runtime.discoveryName());
		lines.append(
			QStringLiteral("Missing components: ") +
			(m_runtime.m_missingComponents.isEmpty()
				 ? QStringLiteral("none")
				 : m_runtime.m_missingComponents.join(QStringLiteral(", ")))
		);
		lines.append(
			QStringLiteral("Recovery command: ") +
			(m_runtime.m_recoveryCommand.isEmpty() ? QStringLiteral("none")
												   : m_runtime.m_recoveryCommand)
		);
		if (!m_details.isEmpty())
		{
			lines.append(QStringLiteral("Details: ") + m_details);
		}
		if (!m_runtime.m_error.isEmpty() && m_runtime.m_state != SpeechRuntime::State::Missing)
		{
			lines.append(QStringLiteral("Runtime error: ") + m_runtime.m_error);
		}
		if (!m_logs.isEmpty())
		{
			lines.append(QStringLiteral("Log:"));
			for (const QString& line : m_logs)
			{
				lines.append(QStringLiteral("  ") + line);
			}
		}
		return redact(lines.join(QLatin1Char('\n')));
	}

	void SpeechSetupController::appendLog(const QString& line)
	{
		QString cleaned = redact(line.trimmed());
		if (cleaned.isEmpty())
		{
			return;
		}
		if (cleaned.size() > c_maxLogLineChars)
		{
			cleaned = cleaned.left(c_maxLogLineChars) + QStringLiteral("…");
		}
		m_logs.append(cleaned);
		while (m_logs.size() > c_maxLogLines)
		{
			m_logs.removeFirst();
		}
		emit logAppended(cleaned);
	}

	void
	SpeechSetupController::setState(State state, const QString& summary, const QString& details)
	{
		m_state = state;
		m_summary = summary;
		m_details = details;
		emit stateChanged();
	}

	void SpeechSetupController::refresh()
	{
		if (m_installing || m_verifying || m_models->isInstalling())
		{
			return;
		}
		SpeechRuntimeOptions options;
		options.m_applicationDirectory = m_applicationDirectory;
		options.m_workingDirectory = m_workingDirectory;
		options.m_configuredPython = m_projects->whisper().m_python;
		m_runtime = SpeechRuntimeResolver::resolve(options);
		const QString modelId = selectedModelId();
		m_modelStatus = m_models->status(modelId);
		const QString key = runtimeKey();
		const QString configurationKey = key + QLatin1Char('|') + m_modelStatus.stateName() +
			QLatin1Char('|') + m_modelStatus.m_directory;
		const bool configurationChanged =
			!m_lastConfigurationKey.isEmpty() && configurationKey != m_lastConfigurationKey;
		m_lastConfigurationKey = configurationKey;
		if (key != m_verifiedRuntimeKey || modelId != m_verifiedModelId ||
			m_modelStatus.m_directory != m_verifiedDirectory ||
			m_modelStatus.m_state != SpeechModelStatus::State::Present)
		{
			m_verifiedModelId.clear();
			m_verifiedDirectory.clear();
			m_verifiedRevision.clear();
			m_verifiedRuntimeKey.clear();
		}
		if (configurationChanged)
		{
			emit workerConfigurationChanged();
		}
		if (!m_runtime.isValid())
		{
			setState(
				State::WorkerMissing,
				QStringLiteral("Worker missing or incompatible"),
				m_runtime.m_error
			);
			return;
		}
		if (m_modelStatus.m_state == SpeechModelStatus::State::Missing)
		{
			const auto entry = selectedModel();
			QString details =
				QStringLiteral("Model: %1 (%2)\nLocation: %3")
					.arg(
						entry ? entry->m_displayName : modelId,
						modelId,
						QDir::toNativeSeparators(QDir(m_models->cacheRoot()).filePath(modelId))
					);
			setState(
				State::RuntimeReadyModelAbsent,
				QStringLiteral("Runtime ready; model not installed"),
				details
			);
			return;
		}
		if (m_modelStatus.m_state == SpeechModelStatus::State::Present)
		{
			const auto entry = selectedModel();
			const QString info =
				QStringLiteral(
					"Model: %1 (%2)\nDirectory: %3\nDevice: %4\nCompute: %5\nLanguage: %6"
				)
					.arg(
						entry ? entry->m_displayName : modelId,
						modelId,
						QDir::toNativeSeparators(m_modelStatus.m_directory),
						m_projects->whisper().m_device,
						m_projects->whisper().m_computeType,
						m_projects->whisper().m_language
					);
			const bool verified = !m_verifiedModelId.isEmpty() && m_verifiedModelId == modelId &&
				m_verifiedDirectory == m_modelStatus.m_directory && m_verifiedRuntimeKey == key;
			if (verified)
			{
				setState(
					State::Ready,
					QStringLiteral("Ready: %1 · %2 · %3")
						.arg(
							entry ? entry->m_displayName : modelId,
							m_projects->whisper().m_device,
							m_projects->whisper().m_language
						),
					info
				);
			}
			else
			{
				setState(
					State::ModelPresent, QStringLiteral("Model present; verify offline"), info
				);
			}
			return;
		}
		if (m_modelStatus.m_state == SpeechModelStatus::State::Incomplete ||
			m_modelStatus.m_state == SpeechModelStatus::State::Invalid)
		{
			setState(
				State::Failed,
				QStringLiteral("Model files are damaged or incomplete"),
				m_modelStatus.m_error
			);
			return;
		}
		setState(
			State::Failed,
			QStringLiteral("Model is not supported by the manifest"),
			m_modelStatus.m_error
		);
	}

	bool SpeechSetupController::startInstall()
	{
		if (m_installing || m_models->isInstalling())
		{
			return false;
		}
		if (!m_runtime.isValid())
		{
			appendLog(QStringLiteral("Cannot install a model: worker runtime is missing"));
			setState(
				State::WorkerMissing,
				QStringLiteral("Worker missing or incompatible"),
				m_runtime.m_error
			);
			return false;
		}
		const auto entry = selectedModel();
		if (!entry)
		{
			setState(
				State::Failed,
				QStringLiteral("Model is not supported by the manifest"),
				m_modelStatus.m_error
			);
			return false;
		}
		if (m_modelStatus.m_state == SpeechModelStatus::State::Present)
		{
			appendLog(QStringLiteral("Using existing compatible cached model"));
			refresh();
			return true;
		}
		m_installing = true;
		appendLog(QStringLiteral("Installing %1 (%2 download) after explicit consent")
					  .arg(entry->m_displayName, humanBytes(entry->m_downloadBytes)));
		setState(
			State::Installing,
			QStringLiteral("Installing ") + entry->m_displayName,
			QStringLiteral("Downloading to %1")
				.arg(QDir::toNativeSeparators(
					QDir(m_models->cacheRoot())
						.filePath(entry->m_id + QLatin1Char('-') + entry->m_revision)
				))
		);
		m_models->install(
			entry->m_id,
			[this, requested = entry->m_id](bool ok, const QString& error)
			{
				m_installing = false;
				if (ok)
				{
					appendLog(QStringLiteral("Model installed and activated"));
					refresh();
					emit workerConfigurationChanged();
					if (m_verifyAfterInstall)
					{
						m_verifyAfterInstall = false;
						appendLog(QStringLiteral("Verifying restored model installation offline"));
						if (!verifyOffline())
						{
							appendLog(QStringLiteral("Restored model verification could not start")
							);
						}
					}
					return;
				}
				m_verifyAfterInstall = false;
				if (error.contains(QStringLiteral("cancel"), Qt::CaseInsensitive))
				{
					appendLog(QStringLiteral("Installation cancelled; previous model retained"));
					refresh();
					m_details = QStringLiteral("Installation cancelled; previous model retained");
					emit stateChanged();
					return;
				}
				appendLog(QStringLiteral("Install failed for %1: %2").arg(requested, error));
				setState(State::Failed, QStringLiteral("Model install failed"), error);
			}
		);
		return true;
	}

	bool SpeechSetupController::restoreModelInstallation()
	{
		if (m_verifying || m_installing || m_models->isInstalling())
		{
			return false;
		}
		refresh();
		if (!m_runtime.isValid())
		{
			appendLog(QStringLiteral("Cannot restore a model: worker runtime is missing"));
			setState(
				State::WorkerMissing,
				QStringLiteral("Worker missing or incompatible"),
				m_runtime.m_error
			);
			return false;
		}
		const auto entry = selectedModel();
		if (!entry)
		{
			setState(
				State::Failed,
				QStringLiteral("Model is not supported by the manifest"),
				m_modelStatus.m_error
			);
			return false;
		}
		if (m_modelStatus.m_state == SpeechModelStatus::State::Present)
		{
			return verifyOffline();
		}
		appendLog(QStringLiteral(
					  "Restoring %1: damaged or incomplete files will be replaced after a verified "
					  "download"
		)
					  .arg(entry->m_displayName));
		m_verifyAfterInstall = true;
		if (!startInstall())
		{
			m_verifyAfterInstall = false;
			return false;
		}
		if (!m_verifyAfterInstall && m_state == State::Failed)
		{
			return false;
		}
		return true;
	}
	void SpeechSetupController::cancelInstall()
	{
		if (!m_installing && !m_models->isInstalling())
		{
			return;
		}
		appendLog(QStringLiteral("Cancelling model installation"));
		m_models->cancel();
	}

	bool SpeechSetupController::verifyOffline()
	{
		if (m_verifying || m_installing || m_models->isInstalling())
		{
			return false;
		}
		refresh();
		if (!m_runtime.isValid())
		{
			appendLog(QStringLiteral("Offline check failed: worker runtime missing"));
			return false;
		}
		const auto entry = selectedModel();
		if (!entry)
		{
			appendLog(QStringLiteral("Offline check failed: model not listed in manifest"));
			return false;
		}
		if (m_modelStatus.m_state != SpeechModelStatus::State::Present)
		{
			const QString reason = m_modelStatus.m_error.isEmpty()
				? QStringLiteral("model is not present")
				: m_modelStatus.m_error;
			appendLog(QStringLiteral("Offline check failed: ") + reason);
			return false;
		}
		QString verifyError;
		if (!m_models->verifyModel(entry->m_id, &verifyError))
		{
			appendLog(QStringLiteral("Offline check failed: ") + verifyError);
			setState(
				State::Failed, QStringLiteral("Model checksum verification failed"), verifyError
			);
			return false;
		}
		const QString fixture = defaultFixturePath();
		if (fixture.isEmpty() || !QFileInfo::exists(fixture))
		{
			const QString message = QStringLiteral("Bundled speech fixture is missing: ") +
				QDir::toNativeSeparators(fixture);
			appendLog(message);
			setState(State::Failed, QStringLiteral("Speech fixture is missing"), message);
			return false;
		}
		WorkerOptions worker;
		worker.m_python = m_runtime.m_python;
		worker.m_scriptPath = m_runtime.m_script;
		worker.m_model = m_modelStatus.m_directory;
		worker.m_device = m_projects->whisper().m_device;
		worker.m_computeType = m_projects->whisper().m_computeType;
		worker.m_cpuThreads = m_projects->whisper().m_cpuThreads;
		worker.m_language = m_projects->whisper().m_language;
		const QStringList arguments = WorkerAdapter::workerArguments(
			worker, QStringLiteral("probe"), fixture, m_expectedPhrase
		);
		if (m_probeProcess)
		{
			m_probeProcess->disconnect(this);
			m_probeProcess->deleteLater();
			m_probeProcess = nullptr;
		}
		m_probeProcess = new QProcess(this);
		m_probeProcess->setProcessChannelMode(QProcess::SeparateChannels);
		m_probeStdout.clear();
		m_probeStderr.clear();
		connect(
			m_probeProcess,
			&QProcess::readyReadStandardOutput,
			this,
			[this]()
			{
				if (!m_probeProcess)
				{
					return;
				}
				m_probeStdout.append(m_probeProcess->readAllStandardOutput());
				if (m_probeStdout.size() > c_maxProbeStdout)
				{
					m_probeStdout = m_probeStdout.right(static_cast<int>(c_maxProbeStdout));
				}
			}
		);
		connect(
			m_probeProcess,
			&QProcess::readyReadStandardError,
			this,
			[this]()
			{
				if (!m_probeProcess)
				{
					return;
				}
				m_probeStderr.append(m_probeProcess->readAllStandardError());
				if (m_probeStderr.size() > c_maxProbeStderr)
				{
					m_probeStderr = m_probeStderr.right(static_cast<int>(c_maxProbeStderr));
				}
			}
		);
		connect(
			m_probeProcess,
			&QProcess::errorOccurred,
			this,
			[this](QProcess::ProcessError processError)
			{
				if (processError == QProcess::FailedToStart)
				{
					failProbe(
						QStringLiteral("Verification worker failed to start: ") +
							(m_probeProcess ? m_probeProcess->errorString() : QString()),
						QString()
					);
				}
			}
		);
		connect(
			m_probeProcess,
			qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
			this,
			[this](int exitCode, QProcess::ExitStatus exitStatus)
			{
				handleProbeFinished(exitCode, exitStatus);
			}
		);
		if (!m_probeTimer)
		{
			m_probeTimer = new QTimer(this);
			m_probeTimer->setSingleShot(true);
			connect(
				m_probeTimer,
				&QTimer::timeout,
				this,
				[this]()
				{
					if (m_probeProcess && m_probeProcess->state() != QProcess::NotRunning)
					{
						m_probeProcess->kill();
					}
					failProbe(
						QStringLiteral("Offline verification timed out"),
						QStringLiteral("Timed out after %1 ms").arg(m_probeTimeoutMs)
					);
				}
			);
		}
		QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
		environment.insert(QStringLiteral("HF_HUB_OFFLINE"), QStringLiteral("1"));
		m_probeProcess->setProcessEnvironment(environment);
		m_probeProcess->setWorkingDirectory(QDir::tempPath());
		m_verifying = true;
		appendLog(
			QStringLiteral("Running offline probe: mode=probe device=%1 compute=%2 language=%3")
				.arg(worker.m_device, worker.m_computeType, worker.m_language)
		);
		setState(
			State::Verifying,
			QStringLiteral("Verifying model offline"),
			QStringLiteral("Loading the model and decoding the bundled speech fixture")
		);
		m_probeTimer->start(m_probeTimeoutMs);
		m_probeProcess->start(worker.m_python, arguments);
		return true;
	}

	void SpeechSetupController::failProbe(const QString& error, const QString& details)
	{
		if (!m_verifying)
		{
			return;
		}
		m_verifying = false;
		if (m_probeTimer)
		{
			m_probeTimer->stop();
		}
		if (m_probeProcess)
		{
			m_probeProcess->disconnect(this);
			if (m_probeProcess->state() != QProcess::NotRunning)
			{
				m_probeProcess->kill();
				m_probeProcess->waitForFinished(500);
			}
			m_probeProcess->deleteLater();
			m_probeProcess = nullptr;
		}
		const QString fullDetails =
			details.isEmpty() ? error : error + QStringLiteral("\n") + details;
		appendLog(QStringLiteral("Offline check failed: ") + error);
		setState(State::Failed, QStringLiteral("Offline verification failed"), fullDetails);
		emit probeFinished(false, error, fullDetails);
	}

	void SpeechSetupController::handleProbeFinished(int exitCode, QProcess::ExitStatus status)
	{
		if (!m_verifying)
		{
			return;
		}
		if (m_probeTimer)
		{
			m_probeTimer->stop();
		}
		if (m_probeProcess)
		{
			m_probeStdout.append(m_probeProcess->readAllStandardOutput());
			m_probeStderr.append(m_probeProcess->readAllStandardError());
		}
		m_verifying = false;
		const QStringList lines = splitLines(m_probeStdout);
		QJsonObject response;
		if (!lines.isEmpty())
		{
			const QJsonDocument document = QJsonDocument::fromJson(lines.last().toUtf8());
			if (document.isObject())
			{
				response = document.object();
			}
		}
		const bool ok = status == QProcess::NormalExit && exitCode == 0 &&
			response.value(QLatin1String("ok")).toBool();
		if (m_probeProcess)
		{
			m_probeProcess->deleteLater();
			m_probeProcess = nullptr;
		}
		if (ok)
		{
			const auto entry = selectedModel();
			m_verifiedRuntimeKey = runtimeKey();
			m_verifiedModelId = selectedModelId();
			m_verifiedDirectory = m_modelStatus.m_directory;
			m_verifiedRevision = entry ? entry->m_revision : QString();
			const QString recognized = response.value(QLatin1String("text")).toString();
			QString details =
				QStringLiteral(
					"Model: %1 (%2)\nDirectory: %3\nDevice: %4\nCompute: %5\nLanguage: %6"
				)
					.arg(
						entry ? entry->m_displayName : selectedModelId(),
						selectedModelId(),
						QDir::toNativeSeparators(m_modelStatus.m_directory),
						m_projects->whisper().m_device,
						m_projects->whisper().m_computeType,
						m_projects->whisper().m_language
					);
			if (!recognized.isEmpty())
			{
				details += QStringLiteral("\nRecognized: ") + recognized;
			}
			appendLog(QStringLiteral("Offline probe passed for %1").arg(selectedModelId()));
			setState(
				State::Ready,
				QStringLiteral("Ready: %1 · %2 · %3")
					.arg(
						entry ? entry->m_displayName : selectedModelId(),
						m_projects->whisper().m_device,
						m_projects->whisper().m_language
					),
				details
			);
			emit probeFinished(true, QString(), details);
			emit workerConfigurationChanged();
			return;
		}
		const QString stage = response.value(QLatin1String("stage")).toString();
		const QString reason = response.value(QLatin1String("exitReason")).toString();
		QString error = response.value(QLatin1String("error")).toString();
		if (error.isEmpty())
		{
			error = QStringLiteral("Worker exited with code %1").arg(exitCode);
		}
		const QString stderrText = QString::fromUtf8(m_probeStderr).trimmed();
		QString details = QStringLiteral("Stage: %1 · exit code: %2 · exit reason: %3")
							  .arg(
								  stage.isEmpty() ? QStringLiteral("unknown") : stage,
								  QString::number(exitCode),
								  reason.isEmpty() ? QStringLiteral("unknown") : reason
							  );
		if (!stderrText.isEmpty())
		{
			details += QStringLiteral("\nstderr: ") + stderrText;
		}
		appendLog(QStringLiteral("Offline probe failed: ") + error);
		setState(
			State::Failed,
			QStringLiteral("Offline verification failed"),
			error + QStringLiteral("\n") + details
		);
		emit probeFinished(false, error, details);
	}

	bool SpeechSetupController::importLocalModel(const QString& folder)
	{
		if (m_verifying || m_installing || m_models->isInstalling())
		{
			return false;
		}
		refresh();
		if (!m_runtime.isValid())
		{
			setState(
				State::WorkerMissing,
				QStringLiteral("Worker missing or incompatible"),
				m_runtime.m_error
			);
			return false;
		}
		QString error;
		if (!m_models->importLocalFolder(selectedModelId(), folder, &error))
		{
			appendLog(QStringLiteral("Local model import failed: ") + error);
			setState(State::Failed, QStringLiteral("Local model import failed"), error);
			return false;
		}
		appendLog(QStringLiteral("Imported local model folder"));
		refresh();
		emit workerConfigurationChanged();
		return true;
	}
} // namespace deck
