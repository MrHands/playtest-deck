#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include "projectstore.hpp"
#include "sessionreader.hpp"

namespace deck
{
	namespace
	{
		QString defaultPythonPath()
		{
			QString relative = QStringLiteral("worker/.venv");
#ifdef Q_OS_WIN
			relative += QStringLiteral("/Scripts/python.exe");
#else
			relative += QStringLiteral("/bin/python");
#endif
			const QString local = QDir::current().absoluteFilePath(relative);
			if (QFileInfo::exists(local))
			{
				return local;
			}
			const QString packaged =
				QDir(QCoreApplication::applicationDirPath())
					.absoluteFilePath(QStringLiteral("../lib/playtest-deck/venv/bin/python"));
			if (QFileInfo::exists(packaged))
			{
				return QDir::cleanPath(packaged);
			}
			const QString venv = ProjectStore::defaultWorkerVenvDirectory();
#ifdef Q_OS_WIN
			return QDir(venv).filePath(QStringLiteral("Scripts/python.exe"));
#else
			return QDir(venv).filePath(QStringLiteral("bin/python"));
#endif
		}

		bool readInteger(
			const QJsonObject& object, const char* key, int minimum, int maximum, int& value
		)
		{
			const QJsonValue raw = object.value(QLatin1String(key));
			if (!raw.isUndefined())
			{
				const int candidate = raw.toInt();
				if (raw.toDouble() != candidate || candidate < minimum || candidate > maximum)
				{
					return false;
				}
				value = candidate;
			}
			return true;
		}
	} // namespace

	bool CaptureBoundaryConfig::isValid() const
	{
		if (m_sourceKind.isEmpty() || m_sourceHint.isEmpty() || m_pixelWidth <= 0 ||
			m_pixelHeight <= 0 || m_scale <= 0)
		{
			return false;
		}
		if (m_fullWindow)
		{
			return m_rectangle == QRect(0, 0, m_pixelWidth, m_pixelHeight);
		}
		return m_rectangle.isValid() && m_rectangle.width() > 0 && m_rectangle.height() > 0 &&
			m_rectangle.left() >= 0 && m_rectangle.top() >= 0 &&
			m_rectangle.right() < m_pixelWidth && m_rectangle.bottom() < m_pixelHeight;
	}

	QJsonObject CaptureBoundaryConfig::toJson() const
	{
		QJsonObject object;
		object.insert(QStringLiteral("sourceKind"), m_sourceKind);
		object.insert(QStringLiteral("sourceHint"), m_sourceHint);
		object.insert(QStringLiteral("pixelWidth"), m_pixelWidth);
		object.insert(QStringLiteral("pixelHeight"), m_pixelHeight);
		object.insert(QStringLiteral("scale"), m_scale);
		object.insert(QStringLiteral("fullWindow"), m_fullWindow);
		QJsonObject rect;
		rect.insert(QStringLiteral("x"), m_rectangle.x());
		rect.insert(QStringLiteral("y"), m_rectangle.y());
		rect.insert(QStringLiteral("width"), m_rectangle.width());
		rect.insert(QStringLiteral("height"), m_rectangle.height());
		object.insert(QStringLiteral("rectangle"), rect);
		return object;
	}

	CaptureBoundaryConfig CaptureBoundaryConfig::fromJson(const QJsonObject& object)
	{
		CaptureBoundaryConfig boundary;
		boundary.m_sourceKind = object.value(QLatin1String("sourceKind")).toString();
		boundary.m_sourceHint = object.value(QLatin1String("sourceHint")).toString();
		boundary.m_pixelWidth = object.value(QLatin1String("pixelWidth")).toInt();
		boundary.m_pixelHeight = object.value(QLatin1String("pixelHeight")).toInt();
		boundary.m_scale = object.value(QLatin1String("scale")).toDouble(1.0);
		boundary.m_fullWindow = object.value(QLatin1String("fullWindow")).toBool();
		const QJsonObject rect = object.value(QLatin1String("rectangle")).toObject();
		boundary.m_rectangle = QRect(
			rect.value(QLatin1String("x")).toInt(),
			rect.value(QLatin1String("y")).toInt(),
			rect.value(QLatin1String("width")).toInt(),
			rect.value(QLatin1String("height")).toInt()
		);
		return boundary;
	}

	bool ProjectStore::validId(const QString& value)
	{
		static const QRegularExpression s_pattern(QStringLiteral("^[a-z0-9][a-z0-9-]{0,62}$"));
		return s_pattern.match(value).hasMatch();
	}

	bool ProjectStore::isReservedId(const QString& value)
	{
		static const QSet<QString> s_reserved{
			QStringLiteral("con"),	QStringLiteral("prn"),	QStringLiteral("aux"),
			QStringLiteral("nul"),	QStringLiteral("com1"), QStringLiteral("com2"),
			QStringLiteral("com3"), QStringLiteral("com4"), QStringLiteral("com5"),
			QStringLiteral("com6"), QStringLiteral("com7"), QStringLiteral("com8"),
			QStringLiteral("com9"), QStringLiteral("lpt1"), QStringLiteral("lpt2"),
			QStringLiteral("lpt3"), QStringLiteral("lpt4"), QStringLiteral("lpt5"),
			QStringLiteral("lpt6"), QStringLiteral("lpt7"), QStringLiteral("lpt8"),
			QStringLiteral("lpt9")
		};
		return s_reserved.contains(value.toLower());
	}

	QString ProjectStore::suggestId(const QString& label)
	{
		QString slug;
		slug.reserve(label.size());
		bool previousHyphen = false;
		for (const QChar character : label.toLower())
		{
			const bool asciiLetter = character >= QLatin1Char('a') && character <= QLatin1Char('z');
			const bool digit = character >= QLatin1Char('0') && character <= QLatin1Char('9');
			if (asciiLetter || digit)
			{
				slug.append(character);
				previousHyphen = false;
			}
			else if (!slug.isEmpty() && !previousHyphen)
			{
				slug.append(QLatin1Char('-'));
				previousHyphen = true;
			}
		}
		while (slug.endsWith(QLatin1Char('-')))
		{
			slug.chop(1);
		}
		if (slug.size() > 63)
		{
			slug.truncate(63);
			while (slug.endsWith(QLatin1Char('-')))
			{
				slug.chop(1);
			}
		}
		if (slug.isEmpty())
		{
			slug = QStringLiteral("project");
		}
		if (isReservedId(slug))
		{
			slug += QStringLiteral("-project");
		}
		return slug;
	}

	QString ProjectStore::defaultDataDirectory()
	{
		const QString location = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
		if (!location.isEmpty())
		{
			return QDir(location).absolutePath();
		}
		return QDir::home().absoluteFilePath(QStringLiteral(".playtest-deck"));
	}

	QString ProjectStore::defaultConfigPath(const QString& dataDirectory)
	{
		return QDir(dataDirectory).absoluteFilePath(QStringLiteral("config.json"));
	}

	QString ProjectStore::defaultWorkerVenvDirectory()
	{
		const QString location =
			QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
		if (!location.isEmpty())
		{
			return QDir(location).absoluteFilePath(QStringLiteral("worker-venv"));
		}
		return QDir::home().absoluteFilePath(QStringLiteral(".local/share/PlaytestDeck/worker-venv")
		);
	}

	QStringList ProjectStore::retiredProjectIds() const
	{
		return m_retiredIds;
	}

	QSet<QString> ProjectStore::ownedProjectIds() const
	{
		QSet<QString> ids;
		const QStringList roots{m_outputDirectory, m_legacyOutputDirectory};
		for (const QString& root : roots)
		{
			if (root.isEmpty() || !QDir(root).exists())
			{
				continue;
			}
			const auto sessions = SessionReader::readAll(root);
			for (const auto& session : sessions)
			{
				if (!session.m_state.m_project.isEmpty())
				{
					ids.insert(session.m_state.m_project);
				}
			}
		}
		const QDir launcherDir(QDir(m_dataDirectory).filePath(QStringLiteral("mirabox")));
		if (launcherDir.exists())
		{
			const QStringList entries = launcherDir.entryList(
				{QStringLiteral("start-*.sh"), QStringLiteral("start-*.svg")}, QDir::Files
			);
			for (const QString& entry : entries)
			{
				const QString stem = QFileInfo(entry).completeBaseName();
				if (stem.startsWith(QStringLiteral("start-")))
				{
					const QString id = stem.mid(QStringLiteral("start-").size());
					if (validId(id))
					{
						ids.insert(id);
					}
				}
			}
		}
		return ids;
	}

	bool ProjectStore::createProject(const ProjectConfig& project, QString* error)
	{
		ProjectConfig cleaned = project;
		cleaned.m_id = cleaned.m_id.trimmed();
		cleaned.m_label = cleaned.m_label.trimmed();
		cleaned.m_repo = cleaned.m_repo.trimmed();
		cleaned.m_prompt = cleaned.m_prompt.trimmed();
		if (!validId(cleaned.m_id))
		{
			if (error)
			{
				*error = QStringLiteral(
					"Project ID must be 1-63 lowercase letters, digits or hyphens, starting with a "
					"letter or digit"
				);
			}
			return false;
		}
		if (isReservedId(cleaned.m_id))
		{
			if (error)
			{
				*error = QStringLiteral("Project ID is a reserved Windows device name");
			}
			return false;
		}
		if (cleaned.m_label.isEmpty())
		{
			if (error)
			{
				*error = QStringLiteral("Project name is required");
			}
			return false;
		}
		if (m_projects.contains(cleaned.m_id))
		{
			if (error)
			{
				*error = QStringLiteral("A project with this ID already exists");
			}
			return false;
		}
		if (m_retiredIds.contains(cleaned.m_id))
		{
			if (error)
			{
				*error = QStringLiteral("Project ID was retired; choose a different ID");
			}
			return false;
		}
		if (ownedProjectIds().contains(cleaned.m_id))
		{
			if (error)
			{
				*error = QStringLiteral("Project ID is owned by retained sessions or launchers");
			}
			return false;
		}
		if (m_configPath.isEmpty())
		{
			if (error)
			{
				*error = QStringLiteral("No configuration path is loaded");
			}
			return false;
		}
		ProjectStore candidate = *this;
		candidate.m_projects.insert(cleaned.m_id, cleaned);
		if (!candidate.save(error))
		{
			return false;
		}
		*this = candidate;
		return true;
	}

	bool
	ProjectStore::updateProject(const ProjectConfig& project, bool clearBoundary, QString* error)
	{
		ProjectConfig cleaned = project;
		cleaned.m_id = cleaned.m_id.trimmed();
		cleaned.m_label = cleaned.m_label.trimmed();
		cleaned.m_repo = cleaned.m_repo.trimmed();
		cleaned.m_prompt = cleaned.m_prompt.trimmed();
		if (!validId(cleaned.m_id))
		{
			if (error)
			{
				*error = QStringLiteral("Invalid project ID");
			}
			return false;
		}
		if (cleaned.m_label.isEmpty())
		{
			if (error)
			{
				*error = QStringLiteral("Project name is required");
			}
			return false;
		}
		if (!m_projects.contains(cleaned.m_id))
		{
			if (error)
			{
				*error = QStringLiteral("Project not found");
			}
			return false;
		}
		if (m_configPath.isEmpty())
		{
			if (error)
			{
				*error = QStringLiteral("No configuration path is loaded");
			}
			return false;
		}
		ProjectStore candidate = *this;
		candidate.m_projects.insert(cleaned.m_id, cleaned);
		if (clearBoundary)
		{
			candidate.m_boundaries.remove(cleaned.m_id);
			candidate.m_boundaryExtras.remove(cleaned.m_id);
		}
		if (!candidate.save(error))
		{
			return false;
		}
		*this = candidate;
		return true;
	}

	bool ProjectStore::removeProject(const QString& id, QString* error)
	{
		if (!validId(id) || !m_projects.contains(id))
		{
			if (error)
			{
				*error = QStringLiteral("Project not found");
			}
			return false;
		}
		if (m_configPath.isEmpty())
		{
			if (error)
			{
				*error = QStringLiteral("No configuration path is loaded");
			}
			return false;
		}
		ProjectStore candidate = *this;
		candidate.m_projects.remove(id);
		candidate.m_boundaries.remove(id);
		candidate.m_boundaryExtras.remove(id);
		candidate.m_projectExtras.remove(id);
		if (!candidate.m_retiredIds.contains(id))
		{
			candidate.m_retiredIds.append(id);
		}
		if (!candidate.save(error))
		{
			return false;
		}
		*this = candidate;
		return true;
	}

	bool ProjectStore::updateWhisper(const WhisperConfig& whisper, QString* error)
	{
		if (whisper.m_device != QStringLiteral("cpu") && whisper.m_device != QStringLiteral("cuda"))
		{
			if (error)
			{
				*error = QStringLiteral("whisper.device must be cpu or cuda");
			}
			return false;
		}
		if (whisper.m_computeType.trimmed().isEmpty() || whisper.m_cpuThreads < 1 ||
			whisper.m_cpuThreads > 128 || whisper.m_language.trimmed().isEmpty() ||
			whisper.m_model.trimmed().isEmpty())
		{
			if (error)
			{
				*error = QStringLiteral("Whisper settings are incomplete or out of range");
			}
			return false;
		}
		if (m_configPath.isEmpty())
		{
			if (error)
			{
				*error = QStringLiteral("No configuration path is loaded");
			}
			return false;
		}
		ProjectStore candidate = *this;
		candidate.m_whisper = whisper;
		if (!candidate.save(error))
		{
			return false;
		}
		*this = candidate;
		return true;
	}

	bool ProjectStore::updateRecording(const RecordingConfig& recording, QString* error)
	{
		if (recording.m_maxSeconds < 1 || recording.m_maxSeconds > 3600)
		{
			if (error)
			{
				*error = QStringLiteral("Recording limit must be between 1 and 3600 seconds");
			}
			return false;
		}
		if (recording.m_audioDeviceId.size() > 4096)
		{
			if (error)
			{
				*error = QStringLiteral("Microphone device identifier is too long");
			}
			return false;
		}
		if (m_configPath.isEmpty())
		{
			if (error)
			{
				*error = QStringLiteral("No configuration path is loaded");
			}
			return false;
		}
		ProjectStore candidate = *this;
		candidate.m_recording = recording;
		if (!candidate.save(error))
		{
			return false;
		}
		*this = candidate;
		return true;
	}

	void ProjectStore::ensureDefaultProject()
	{
		if (!m_projects.isEmpty())
		{
			return;
		}
		ProjectConfig project;
		project.m_id = QStringLiteral("demo");
		project.m_label = QStringLiteral("Demo");
		m_projects.insert(project.m_id, project);
	}

	bool ProjectStore::load(const QString& file, QString* error)
	{
		return loadJson(QFileInfo(file).absoluteFilePath(), error);
	}

	bool ProjectStore::loadLegacy(
		const QString& legacyFile, const QString& dataDirectory, QString* error
	)
	{
		const QString source = QFileInfo(legacyFile).absoluteFilePath();
		if (!loadJson(source, error))
		{
			return false;
		}
		m_legacyOutputDirectory = m_outputDirectory;
		m_dataDirectory = QDir(dataDirectory).absolutePath();
		QDir().mkpath(m_dataDirectory);
		m_configPath = defaultConfigPath(m_dataDirectory);
		m_outputDirectory = QDir(m_dataDirectory).absoluteFilePath(QStringLiteral("sessions"));
		QDir().mkpath(m_outputDirectory);
		return save(error);
	}

	bool ProjectStore::loadJson(const QString& file, QString* error)
	{
		QFile input(file);
		if (!input.open(QIODevice::ReadOnly))
		{
			if (error)
			{
				*error = QStringLiteral("Cannot read configuration: ") + input.errorString();
			}
			return false;
		}
		QJsonParseError parseError;
		const QJsonDocument document = QJsonDocument::fromJson(input.readAll(), &parseError);
		if (parseError.error != QJsonParseError::NoError || !document.isObject())
		{
			if (error)
			{
				*error = QStringLiteral("Invalid configuration JSON");
			}
			return false;
		}
		const QJsonObject root = document.object();
		const QJsonValue projectsValue = root.value(QLatin1String("projects"));
		if (!projectsValue.isObject())
		{
			if (error)
			{
				*error = QStringLiteral("projects must be an object");
			}
			return false;
		}
		const QDir base = QFileInfo(file).absoluteDir();
		QMap<QString, ProjectConfig> projects;
		QMap<QString, QJsonObject> projectExtras;
		const QJsonObject projectsObject = projectsValue.toObject();
		for (auto it = projectsObject.constBegin(); it != projectsObject.constEnd(); ++it)
		{
			const QJsonObject projectObject = it.value().toObject();
			const QString label = projectObject.value(QLatin1String("label")).toString();
			if (!validId(it.key()) || label.trimmed().isEmpty())
			{
				if (error)
				{
					*error = QStringLiteral("Invalid project: ") + it.key();
				}
				return false;
			}
			const QJsonValue repoValue = projectObject.value(QLatin1String("repo"));
			if (!repoValue.isUndefined() && !repoValue.isString())
			{
				if (error)
				{
					*error = QStringLiteral("repo must be a path");
				}
				return false;
			}
			ProjectConfig project;
			project.m_id = it.key();
			project.m_label = label;
			project.m_repo = repoValue.toString();
			if (!project.m_repo.isEmpty())
			{
				project.m_repo = base.absoluteFilePath(project.m_repo);
				project.m_repo = QDir::cleanPath(project.m_repo);
			}
			project.m_prompt = projectObject.value(QLatin1String("prompt")).toString();
			projects.insert(it.key(), project);
			projectExtras.insert(it.key(), projectObject);
		}

		const QJsonObject recordingObject = root.value(QLatin1String("recording")).toObject();
		const QJsonObject whisperObject = root.value(QLatin1String("whisper")).toObject();
		RecordingConfig recording;
		recording.m_ffmpeg =
			recordingObject.value(QLatin1String("ffmpeg")).toString(QStringLiteral("ffmpeg"));
		recording.m_windowsDevice =
			recordingObject.value(QLatin1String("windowsDevice")).toString();
		recording.m_linuxDevice =
			recordingObject.value(QLatin1String("linuxDevice")).toString(QStringLiteral("default"));
		recording.m_audioDeviceId = recordingObject.value(QLatin1String("audioDevice")).toString();
		recording.m_maxSeconds = 600;
		if (!readInteger(recordingObject, "maxSeconds", 1, 3600, recording.m_maxSeconds))
		{
			if (error)
			{
				*error = QStringLiteral("maxSeconds must be 1-3600");
			}
			return false;
		}
		const QString device =
			whisperObject.value(QLatin1String("device")).toString(QStringLiteral("cpu"));
		if (device != QStringLiteral("cpu") && device != QStringLiteral("cuda"))
		{
			if (error)
			{
				*error = QStringLiteral("whisper.device must be cpu or cuda");
			}
			return false;
		}
		WhisperConfig whisper;
		whisper.m_device = device;
		whisper.m_python = whisperObject.value(QLatin1String("python")).toString();
		if (!whisper.m_python.isEmpty())
		{
			whisper.m_python = QDir::cleanPath(base.absoluteFilePath(whisper.m_python));
		}
		whisper.m_model =
			whisperObject.value(QLatin1String("model")).toString(QStringLiteral("small"));
		whisper.m_computeType =
			whisperObject.value(QLatin1String("computeType")).toString(QStringLiteral("int8"));
		whisper.m_language =
			whisperObject.value(QLatin1String("language")).toString(QStringLiteral("auto"));
		whisper.m_cpuThreads = 4;
		if (!readInteger(whisperObject, "cpuThreads", 1, 128, whisper.m_cpuThreads))
		{
			if (error)
			{
				*error = QStringLiteral("Invalid CPU thread count");
			}
			return false;
		}
		const QJsonObject screenshotObject = root.value(QLatin1String("screenshot")).toObject();
		ScreenshotConfig screenshot;
		screenshot.m_linuxTool = screenshotObject.value(QLatin1String("linuxTool"))
									 .toString(QStringLiteral("spectacle"));
		const QStringList tools{
			QStringLiteral("spectacle"),
			QStringLiteral("grim"),
			QStringLiteral("gnome-screenshot"),
			QStringLiteral("none")
		};
		if (!tools.contains(screenshot.m_linuxTool))
		{
			if (error)
			{
				*error = QStringLiteral("Unsupported Linux screenshot tool");
			}
			return false;
		}
		QMap<QString, CaptureBoundaryConfig> boundaries;
		QMap<QString, QJsonObject> boundaryExtras;
		const QJsonObject boundariesObject =
			root.value(QLatin1String("captureBoundaries")).toObject();
		for (auto it = boundariesObject.constBegin(); it != boundariesObject.constEnd(); ++it)
		{
			if (validId(it.key()) && it.value().isObject())
			{
				boundaries.insert(it.key(), CaptureBoundaryConfig::fromJson(it.value().toObject()));
				boundaryExtras.insert(it.key(), it.value().toObject());
			}
		}
		QStringList retired;
		const QJsonValue retiredValue = root.value(QLatin1String("retiredProjectIds"));
		if (!retiredValue.isUndefined())
		{
			if (!retiredValue.isArray())
			{
				if (error)
				{
					*error = QStringLiteral("retiredProjectIds must be an array");
				}
				return false;
			}
			for (const QJsonValue& value : retiredValue.toArray())
			{
				const QString id = value.toString();
				if (!value.isString() || !validId(id))
				{
					if (error)
					{
						*error = QStringLiteral("Invalid retired project ID");
					}
					return false;
				}
				if (!retired.contains(id))
				{
					retired.append(id);
				}
			}
		}

		m_configPath = file;
		m_dataDirectory = base.absolutePath();
		const QJsonValue outputValue = root.value(QLatin1String("outputDir"));
		if (outputValue.isString())
		{
			m_outputDirectory = QDir::cleanPath(base.absoluteFilePath(outputValue.toString()));
		}
		else
		{
			m_outputDirectory = base.absoluteFilePath(QStringLiteral("sessions"));
		}
		m_legacyOutputDirectory = root.value(QLatin1String("legacyOutputDir")).toString();
		m_projects = projects;
		m_recording = recording;
		m_whisper = whisper;
		m_screenshot = screenshot;
		m_boundaries = boundaries;
		m_projectExtras = projectExtras;
		m_boundaryExtras = boundaryExtras;
		m_extraRoot = root;
		m_retiredIds = retired;
		return true;
	}

	bool ProjectStore::save(QString* error) const
	{
		if (m_configPath.isEmpty())
		{
			if (error)
			{
				*error = QStringLiteral("No configuration path is loaded");
			}
			return false;
		}
		QDir().mkpath(QFileInfo(m_configPath).absolutePath());
		const QJsonDocument document(toJson());
		const QByteArray bytes = document.toJson(QJsonDocument::Indented);
		if (m_writer)
		{
			QString writerError;
			if (!m_writer(m_configPath, bytes, &writerError))
			{
				if (error)
				{
					*error = writerError;
				}
				return false;
			}
			return true;
		}
		QSaveFile file(m_configPath);
		if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
		{
			if (error)
			{
				*error = file.errorString();
			}
			return false;
		}
		return true;
	}

	void ProjectStore::setAtomicWriter(AtomicWriter writer)
	{
		m_writer = std::move(writer);
	}

	QJsonObject ProjectStore::toJson() const
	{
		QJsonObject root = m_extraRoot;
		root.insert(QStringLiteral("outputDir"), m_outputDirectory);
		if (!m_legacyOutputDirectory.isEmpty())
		{
			root.insert(QStringLiteral("legacyOutputDir"), m_legacyOutputDirectory);
		}
		else
		{
			root.remove(QStringLiteral("legacyOutputDir"));
		}
		QJsonObject projects;
		for (auto it = m_projects.constBegin(); it != m_projects.constEnd(); ++it)
		{
			QJsonObject project = m_projectExtras.value(it.key());
			project.insert(QStringLiteral("label"), it.value().m_label);
			if (!it.value().m_repo.isEmpty())
			{
				project.insert(QStringLiteral("repo"), it.value().m_repo);
			}
			else
			{
				project.remove(QStringLiteral("repo"));
			}
			if (!it.value().m_prompt.isEmpty())
			{
				project.insert(QStringLiteral("prompt"), it.value().m_prompt);
			}
			else
			{
				project.remove(QStringLiteral("prompt"));
			}
			projects.insert(it.key(), project);
		}
		root.insert(QStringLiteral("projects"), projects);
		QJsonObject recording = m_extraRoot.value(QLatin1String("recording")).toObject();
		recording.insert(QStringLiteral("ffmpeg"), m_recording.m_ffmpeg);
		recording.insert(QStringLiteral("windowsDevice"), m_recording.m_windowsDevice);
		recording.insert(QStringLiteral("linuxDevice"), m_recording.m_linuxDevice);
		if (!m_recording.m_audioDeviceId.isEmpty())
		{
			recording.insert(QStringLiteral("audioDevice"), m_recording.m_audioDeviceId);
		}
		else
		{
			recording.remove(QStringLiteral("audioDevice"));
		}
		recording.insert(QStringLiteral("maxSeconds"), m_recording.m_maxSeconds);
		root.insert(QStringLiteral("recording"), recording);
		QJsonObject screenshot = m_extraRoot.value(QLatin1String("screenshot")).toObject();
		screenshot.insert(QStringLiteral("linuxTool"), m_screenshot.m_linuxTool);
		root.insert(QStringLiteral("screenshot"), screenshot);
		QJsonObject whisper = m_extraRoot.value(QLatin1String("whisper")).toObject();
		whisper.insert(QStringLiteral("python"), m_whisper.m_python);
		whisper.insert(QStringLiteral("model"), m_whisper.m_model);
		whisper.insert(QStringLiteral("device"), m_whisper.m_device);
		whisper.insert(QStringLiteral("computeType"), m_whisper.m_computeType);
		whisper.insert(QStringLiteral("language"), m_whisper.m_language);
		whisper.insert(QStringLiteral("cpuThreads"), m_whisper.m_cpuThreads);
		root.insert(QStringLiteral("whisper"), whisper);
		QJsonObject boundaries;
		for (auto it = m_boundaries.constBegin(); it != m_boundaries.constEnd(); ++it)
		{
			QJsonObject boundary = m_boundaryExtras.value(it.key());
			const QJsonObject known = it.value().toJson();
			for (auto knownIt = known.constBegin(); knownIt != known.constEnd(); ++knownIt)
			{
				boundary.insert(knownIt.key(), knownIt.value());
			}
			boundaries.insert(it.key(), boundary);
		}
		root.insert(QStringLiteral("captureBoundaries"), boundaries);
		if (!m_retiredIds.isEmpty())
		{
			QJsonArray retired;
			for (const QString& id : m_retiredIds)
			{
				retired.append(id);
			}
			root.insert(QStringLiteral("retiredProjectIds"), retired);
		}
		else
		{
			root.remove(QStringLiteral("retiredProjectIds"));
		}
		return root;
	}

	QString ProjectStore::configPath() const
	{
		return m_configPath;
	}

	QString ProjectStore::dataDirectory() const
	{
		return m_dataDirectory;
	}

	QString ProjectStore::outputDirectory() const
	{
		return m_outputDirectory;
	}

	QString ProjectStore::legacyOutputDirectory() const
	{
		return m_legacyOutputDirectory;
	}

	const QMap<QString, ProjectConfig>& ProjectStore::projects() const
	{
		return m_projects;
	}

	std::optional<ProjectConfig> ProjectStore::project(const QString& id) const
	{
		const auto it = m_projects.constFind(id);
		if (it == m_projects.constEnd())
		{
			return std::nullopt;
		}
		return it.value();
	}

	const RecordingConfig& ProjectStore::recording() const
	{
		return m_recording;
	}

	const ScreenshotConfig& ProjectStore::screenshot() const
	{
		return m_screenshot;
	}

	const WhisperConfig& ProjectStore::whisper() const
	{
		return m_whisper;
	}

	const QMap<QString, CaptureBoundaryConfig>& ProjectStore::boundaries() const
	{
		return m_boundaries;
	}

	std::optional<CaptureBoundaryConfig> ProjectStore::boundary(const QString& projectId) const
	{
		const auto it = m_boundaries.constFind(projectId);
		if (it == m_boundaries.constEnd())
		{
			return std::nullopt;
		}
		return it.value();
	}

	void ProjectStore::setBoundary(const QString& projectId, const CaptureBoundaryConfig& boundary)
	{
		if (validId(projectId))
		{
			m_boundaries.insert(projectId, boundary);
		}
	}

	bool ProjectStore::updateBoundary(
		const QString& projectId, const CaptureBoundaryConfig& boundary, QString* error
	)
	{
		const QString id = projectId.trimmed();
		if (!validId(id) || !m_projects.contains(id))
		{
			if (error)
			{
				*error = QStringLiteral("Project not found");
			}
			return false;
		}
		if (!boundary.isValid())
		{
			if (error)
			{
				*error = QStringLiteral("Invalid capture area");
			}
			return false;
		}
		if (m_configPath.isEmpty())
		{
			if (error)
			{
				*error = QStringLiteral("No configuration path is loaded");
			}
			return false;
		}
		ProjectStore candidate = *this;
		candidate.m_boundaries.insert(id, boundary);
		if (!candidate.save(error))
		{
			return false;
		}
		*this = candidate;
		return true;
	}

	bool ProjectStore::clearBoundary(const QString& projectId, QString* error)
	{
		const QString id = projectId.trimmed();
		if (!validId(id) || !m_projects.contains(id))
		{
			if (error)
			{
				*error = QStringLiteral("Project not found");
			}
			return false;
		}
		if (m_configPath.isEmpty())
		{
			if (error)
			{
				*error = QStringLiteral("No configuration path is loaded");
			}
			return false;
		}
		ProjectStore candidate = *this;
		candidate.m_boundaries.remove(id);
		candidate.m_boundaryExtras.remove(id);
		if (!candidate.save(error))
		{
			return false;
		}
		*this = candidate;
		return true;
	}
} // namespace deck
