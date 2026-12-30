#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QLockFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QThread>
#include <QtConcurrentRun>

#include "projectstore.hpp"
#include "sessionstore.hpp"

namespace deck
{
	namespace
	{
		constexpr qint64 c_minPngBytes = 8;
		constexpr qint64 c_minWavBytes = 44;

		bool fileLargerThan(const QString& path, qint64 minimum)
		{
			const QFileInfo info(path);
			return info.exists() && info.size() > minimum;
		}

		bool saveBytesAtomically(const QString& path, const QByteArray& bytes, QString* error)
		{
			QDir().mkpath(QFileInfo(path).absolutePath());
			QSaveFile file(path);
			if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() ||
				!file.commit())
			{
				if (error)
				{
					*error = QStringLiteral("Cannot write ") + path + QStringLiteral(": ") +
						file.errorString();
				}
				return false;
			}
			return true;
		}

		void secureDirectory(const QString& path)
		{
			QDir().mkpath(path);
#ifndef Q_OS_WIN
			QFile::setPermissions(
				path, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner
			);
#endif
		}

		void markJobByScreenshot(
			SessionState& session,
			const QString& observationId,
			const QString& screenshotId,
			const QString& status,
			const QString& error
		)
		{
			for (auto& job : session.m_pendingJobs)
			{
				if (job.m_observationId == observationId && job.m_screenshotId == screenshotId)
				{
					job.m_status = status;
					job.m_error = error;
				}
			}
		}
	} // namespace

	SessionStore::SessionStore(QObject* parent) : QObject(parent)
	{
	}

	SessionStore::~SessionStore()
	{
		waitForWrites();
		releaseWriterLock();
	}

	bool SessionStore::setOutputDirectory(const QString& directory, QString* error)
	{
		if (directory.trimmed().isEmpty())
		{
			if (error)
			{
				*error = QStringLiteral("Output directory is empty");
			}
			return false;
		}
		m_outputDirectory = QDir::cleanPath(QDir(directory).absolutePath());
		if (!QDir().mkpath(m_outputDirectory))
		{
			if (error)
			{
				*error = QStringLiteral("Cannot create output directory");
			}
			return false;
		}
		secureDirectory(m_outputDirectory);
		return true;
	}

	QString SessionStore::outputDirectory() const
	{
		return m_outputDirectory;
	}

	bool SessionStore::acquireWriterLock(QString* error)
	{
		if (m_lock)
		{
			return true;
		}
		if (m_outputDirectory.isEmpty())
		{
			if (error)
			{
				*error = QStringLiteral("Output directory is not configured");
			}
			return false;
		}
		auto* lock = new QLockFile(
			QDir(m_outputDirectory).absoluteFilePath(QStringLiteral(".playtest-deck.lock"))
		);
		lock->setStaleLockTime(30000);
		if (!lock->tryLock(0))
		{
			if (error)
			{
				*error = QStringLiteral("Another Playtest Deck writer owns this output directory");
			}
			delete lock;
			return false;
		}
		m_lock = lock;
		return true;
	}

	void SessionStore::releaseWriterLock()
	{
		if (!m_lock)
		{
			return;
		}
		m_lock->unlock();
		delete m_lock;
		m_lock = nullptr;
	}

	bool SessionStore::writerLockHeld() const
	{
		return m_lock != nullptr;
	}

	bool SessionStore::recover(const QString& nowIso, QString* error)
	{
		if (!m_lock)
		{
			if (error)
			{
				*error = QStringLiteral("Writer lock is required before recovery");
			}
			return false;
		}
		const QRegularExpression sessionPattern(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}-\\d{3,}$"));
		QDir root(m_outputDirectory);
		const auto projectDirs = root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
		for (const auto& projectInfo : projectDirs)
		{
			if (!ProjectStore::validId(projectInfo.fileName()))
			{
				continue;
			}
			QDir projectDir(projectInfo.absoluteFilePath());
			const auto sessionDirs =
				projectDir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
			for (const auto& sessionInfo : sessionDirs)
			{
				if (!sessionPattern.match(sessionInfo.fileName()).hasMatch())
				{
					continue;
				}
				QFile file(
					QDir(sessionInfo.absoluteFilePath()).filePath(QStringLiteral("session.json"))
				);
				if (!file.open(QIODevice::ReadOnly))
				{
					continue;
				}
				const QByteArray contents = file.readAll();
				file.close();
				QJsonParseError parseError;
				const QJsonDocument document = QJsonDocument::fromJson(contents, &parseError);
				if (parseError.error != QJsonParseError::NoError || !document.isObject())
				{
					continue;
				}
				const QJsonObject object = document.object();
				const QJsonValue schemaValue = object.value(QLatin1String("schema"));
				if (!schemaValue.isDouble() || schemaValue.toInt() != 3)
				{
					// Legacy schemas and unknown future formats stay untouched.
					continue;
				}
				SessionState session = SessionState::fromJson(object);
				if (session.m_project != projectInfo.fileName() ||
					session.m_id != sessionInfo.fileName() ||
					!object.value(QLatin1String("observations")).isArray())
				{
					continue;
				}
				const QString key = session.key();
				if (session.m_status != SessionStatus::Complete)
				{
					session.m_status = SessionStatus::Finalizing;
					if (session.m_endedAt.isEmpty())
					{
						session.m_endedAt = nowIso;
					}
					if (session.m_gitStatus == QStringLiteral("pending"))
					{
						session.m_gitStatus = QStringLiteral("unavailable");
						session.m_hasGit = false;
					}
					for (auto& observation : session.m_observations)
					{
						for (auto& shot : observation.m_screenshots)
						{
							if (shot.m_status == QStringLiteral("pending"))
							{
								const QString absolute =
									QDir(sessionInfo.absoluteFilePath()).filePath(shot.m_path);
								if (fileLargerThan(absolute, c_minPngBytes))
								{
									shot.m_status = QStringLiteral("saved");
									markJobByScreenshot(
										session,
										observation.m_id,
										shot.m_id,
										QStringLiteral("done"),
										{}
									);
								}
								else
								{
									shot.m_status = QStringLiteral("failed");
									shot.m_error =
										QStringLiteral("Service interrupted during capture");
									markJobByScreenshot(
										session,
										observation.m_id,
										shot.m_id,
										QStringLiteral("failed"),
										shot.m_error
									);
								}
							}
						}
						if (observation.m_gitStatus == QStringLiteral("pending"))
						{
							observation.m_gitStatus = QStringLiteral("unavailable");
							observation.m_hasGit = false;
						}
						if (observation.m_recordingStatus == QStringLiteral("recording") ||
							observation.m_recordingStatus == QStringLiteral("stopping"))
						{
							const QString audioAbsolute = observation.m_audioPath.isEmpty()
								? QString()
								: QDir(sessionInfo.absoluteFilePath())
									  .filePath(observation.m_audioPath);
							observation.m_audioAvailable = !audioAbsolute.isEmpty() &&
								fileLargerThan(audioAbsolute, c_minWavBytes);
							observation.m_recordingStatus = QStringLiteral("interrupted");
							observation.m_recordingError = QStringLiteral(
								"Service interrupted during recording; original file retained if "
								"present"
							);
							observation.m_transcriptStatus = QStringLiteral("none");
							for (auto& segment : observation.m_audioSegments)
							{
								if (segment.m_status == QStringLiteral("recording") ||
									segment.m_status == QStringLiteral("stopping"))
								{
									const QString absolute = QDir(sessionInfo.absoluteFilePath())
																 .filePath(segment.m_path);
									segment.m_status = QStringLiteral("interrupted");
									segment.m_error = observation.m_recordingError;
									segment.m_available = fileLargerThan(absolute, c_minWavBytes);
								}
							}
						}
						if (observation.m_transcriptStatus == QStringLiteral("queued") ||
							observation.m_transcriptStatus == QStringLiteral("transcribing"))
						{
							observation.m_transcriptStatus = QStringLiteral("queued");
						}
					}
					for (auto& draft : session.m_drafts)
					{
						if (draft.m_status == QStringLiteral("open") ||
							draft.m_status == QStringLiteral("saving"))
						{
							draft.m_status = QStringLiteral("saving");
						}
						if (draft.m_capture.m_status == QStringLiteral("pending"))
						{
							const QString absolute = QDir(sessionInfo.absoluteFilePath())
														 .filePath(draft.m_capture.m_path);
							if (fileLargerThan(absolute, c_minPngBytes))
							{
								draft.m_capture.m_status = QStringLiteral("saved");
							}
							else
							{
								draft.m_capture.m_status = QStringLiteral("failed");
								draft.m_capture.m_error =
									QStringLiteral("Service interrupted during capture");
							}
						}
						if (draft.m_gitStatus == QStringLiteral("pending"))
						{
							draft.m_gitStatus = QStringLiteral("unavailable");
							draft.m_hasGit = false;
						}
						for (auto& take : draft.m_takes)
						{
							if (take.m_status == QStringLiteral("recording") ||
								take.m_status == QStringLiteral("stopping"))
							{
								const QString absolute = take.m_audioPath.isEmpty()
									? QString()
									: QDir(sessionInfo.absoluteFilePath())
										  .filePath(take.m_audioPath);
								take.m_audioAvailable =
									!absolute.isEmpty() && fileLargerThan(absolute, c_minWavBytes);
								take.m_status = QStringLiteral("failed");
								take.m_error =
									QStringLiteral("Service interrupted during recording; original "
												   "file retained if "
												   "present");
							}
							else if (take.m_status == QStringLiteral("queued") ||
									 take.m_status == QStringLiteral("transcribing"))
							{
								take.m_status = QStringLiteral("queued");
							}
						}
					}
					for (auto& job : session.m_pendingJobs)
					{
						if (job.m_status != QStringLiteral("pending") &&
							job.m_status != QStringLiteral("running"))
						{
							continue;
						}
						switch (job.m_kind)
						{
						case JobKind::Capture:
						case JobKind::DraftCapture:
							job.m_status = QStringLiteral("failed");
							if (job.m_error.isEmpty())
							{
								job.m_error = QStringLiteral("Service interrupted during capture");
							}
							break;
						case JobKind::Git:
							job.m_status = QStringLiteral("failed");
							job.m_error = QStringLiteral("Service interrupted during Git snapshot");
							break;
						case JobKind::Recording:
						case JobKind::DraftRecording:
							job.m_status = QStringLiteral("failed");
							job.m_error = QStringLiteral("Service interrupted during recording");
							break;
						case JobKind::Transcription:
						case JobKind::DraftTranscription:
							job.m_status = QStringLiteral("pending");
							job.m_error.clear();
							break;
						}
					}
					QString saveError;
					if (!saveState(session, &saveError))
					{
						if (error)
						{
							*error = saveError;
						}
						return false;
					}
				}
				m_sessions.insert(key, session);
				if (m_latestKey.isEmpty() ||
					session.m_startedAt > m_sessions.value(m_latestKey).m_startedAt)
				{
					m_latestKey = key;
				}
			}
		}
		return true;
	}

	bool SessionStore::saveState(const SessionState& session, QString* error)
	{
		if (m_outputDirectory.isEmpty() || session.m_project.isEmpty() || session.m_id.isEmpty())
		{
			if (error)
			{
				*error = QStringLiteral("Session directory is not configured");
			}
			return false;
		}
		const QString directory = directoryFor(session);
		secureDirectory(directory);
		const QByteArray bytes =
			QJsonDocument(session.toJson()).toJson(QJsonDocument::Indented) + QByteArray("\n");
		const QString path = QDir(directory).filePath(QStringLiteral("session.json"));
		const bool ok =
			m_writer ? m_writer(path, bytes, error) : saveBytesAtomically(path, bytes, error);
		if (ok)
		{
			emit sessionChanged(session.key());
		}
		return ok;
	}

	void SessionStore::writeImageAsync(
		const QString& absolutePath,
		const QImage& image,
		std::function<void(bool, const QString&)> callback
	)
	{
		if (image.isNull())
		{
			if (callback)
			{
				callback(false, QStringLiteral("Capture produced no image"));
			}
			return;
		}
		secureDirectory(QFileInfo(absolutePath).absolutePath());
		auto* watcher = new QFutureWatcher<QString>(this);
		connect(
			watcher,
			&QFutureWatcher<QString>::finished,
			this,
			[this, watcher, absolutePath, callback = std::move(callback)]
			{
				const QString error = watcher->result();
				m_watchers.removeAll(watcher);
				watcher->deleteLater();
				const bool ok = error.isEmpty();
				if (callback)
				{
					callback(ok, error);
				}
				emit writeFinished(absolutePath, ok, error);
			}
		);
		m_watchers.append(watcher);
		const auto hook = m_asyncWriteHook;
		watcher->setFuture(QtConcurrent::run(
			[absolutePath, image, hook]
			{
				if (hook)
				{
					hook();
				}
				QDir().mkpath(QFileInfo(absolutePath).absolutePath());
				QSaveFile file(absolutePath);
				if (!file.open(QIODevice::WriteOnly))
				{
					return file.errorString().isEmpty()
						? QStringLiteral("Cannot open image destination")
						: file.errorString();
				}
				if (!image.save(&file, "PNG"))
				{
					return QStringLiteral("PNG encoding failed");
				}
				if (!file.commit())
				{
					return file.errorString().isEmpty() ? QStringLiteral("Image commit failed")
														: file.errorString();
				}
				return QString();
			}
		));
	}

	void SessionStore::writeBytesAsync(
		const QString& absolutePath,
		const QByteArray& bytes,
		std::function<void(bool, const QString&)> callback
	)
	{
		secureDirectory(QFileInfo(absolutePath).absolutePath());
		auto* watcher = new QFutureWatcher<QString>(this);
		connect(
			watcher,
			&QFutureWatcher<QString>::finished,
			this,
			[this, watcher, absolutePath, callback = std::move(callback)]
			{
				const QString error = watcher->result();
				m_watchers.removeAll(watcher);
				watcher->deleteLater();
				const bool ok = error.isEmpty();
				if (callback)
				{
					callback(ok, error);
				}
				emit writeFinished(absolutePath, ok, error);
			}
		);
		m_watchers.append(watcher);
		const auto hook = m_asyncWriteHook;
		watcher->setFuture(QtConcurrent::run(
			[absolutePath, bytes, hook]
			{
				if (hook)
				{
					hook();
				}
				QString error;
				if (!saveBytesAtomically(absolutePath, bytes, &error))
				{
					return error;
				}
				return QString();
			}
		));
	}

	int SessionStore::pendingWrites() const
	{
		return m_watchers.size();
	}

	bool SessionStore::waitForWrites(int timeoutMs)
	{
		QElapsedTimer timer;
		timer.start();
		while (!m_watchers.isEmpty() && timer.elapsed() < timeoutMs)
		{
			QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
			if (!m_watchers.isEmpty())
			{
				QThread::msleep(2);
			}
		}
		return m_watchers.isEmpty();
	}

	void SessionStore::setAtomicWriter(AtomicWriter writer)
	{
		m_writer = std::move(writer);
	}

	void SessionStore::setAsyncWriteHook(std::function<void()> hook)
	{
		m_asyncWriteHook = std::move(hook);
	}

	const QMap<QString, SessionState>& SessionStore::sessions() const
	{
		return m_sessions;
	}

	SessionState* SessionStore::session(const QString& key)
	{
		auto it = m_sessions.find(key);
		return it == m_sessions.end() ? nullptr : &it.value();
	}

	const SessionState* SessionStore::session(const QString& key) const
	{
		const auto it = m_sessions.constFind(key);
		return it == m_sessions.constEnd() ? nullptr : &it.value();
	}

	void SessionStore::addSession(const SessionState& session)
	{
		const QString key = session.key();
		m_sessions.insert(key, session);
		if (m_latestKey.isEmpty() ||
			session.m_startedAt > m_sessions.value(m_latestKey).m_startedAt)
		{
			m_latestKey = key;
		}
	}

	void SessionStore::removeSession(const QString& key)
	{
		m_sessions.remove(key);
		if (m_activeKey == key)
		{
			m_activeKey.clear();
		}
		if (m_latestKey == key)
		{
			m_latestKey.clear();
		}
	}

	SessionState* SessionStore::activeSession()
	{
		return m_activeKey.isEmpty() ? nullptr : session(m_activeKey);
	}

	const SessionState* SessionStore::activeSession() const
	{
		return m_activeKey.isEmpty() ? nullptr : session(m_activeKey);
	}

	void SessionStore::setActiveSession(const QString& key)
	{
		m_activeKey = key;
	}

	SessionState* SessionStore::latestSession()
	{
		return m_latestKey.isEmpty() ? nullptr : session(m_latestKey);
	}

	const SessionState* SessionStore::latestSession() const
	{
		return m_latestKey.isEmpty() ? nullptr : session(m_latestKey);
	}

	void SessionStore::setLatestSession(const QString& key)
	{
		m_latestKey = key;
	}

	QString SessionStore::createSessionDirectory(
		const QString& project, const QString& localDay, QString* sessionId, QString* error
	)
	{
		if (!ProjectStore::validId(project))
		{
			if (error)
			{
				*error = QStringLiteral("Unknown project");
			}
			return {};
		}
		const QString projectDirectory = QDir(m_outputDirectory).absoluteFilePath(project);
		secureDirectory(projectDirectory);
		for (int number = 1;; ++number)
		{
			const QString id = localDay + QLatin1Char('-') +
				QStringLiteral("%1").arg(number, 3, 10, QLatin1Char('0'));
			const QString directory = QDir(projectDirectory).absoluteFilePath(id);
			if (QDir(directory).exists())
			{
				continue;
			}
			if (!QDir().mkdir(directory))
			{
				if (QDir(directory).exists())
				{
					continue;
				}
				if (error)
				{
					*error = QStringLiteral("Cannot create session directory");
				}
				return {};
			}
			secureDirectory(directory);
			secureDirectory(QDir(directory).absoluteFilePath(QStringLiteral("screenshots")));
			secureDirectory(QDir(directory).absoluteFilePath(QStringLiteral("audio")));
			if (sessionId)
			{
				*sessionId = id;
			}
			return directory;
		}
	}

	QString SessionStore::directoryFor(const SessionState& session) const
	{
		return directoryFor(session.m_project, session.m_id);
	}

	QString SessionStore::directoryFor(const QString& project, const QString& id) const
	{
		return QDir(m_outputDirectory).absoluteFilePath(project + QLatin1Char('/') + id);
	}

	QString
	SessionStore::absoluteMediaPath(const SessionState& session, const QString& relative) const
	{
		return QDir(directoryFor(session)).absoluteFilePath(relative);
	}
} // namespace deck
