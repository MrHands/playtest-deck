#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include "projectstore.hpp"

namespace deck
{
	namespace
	{
		QString defaultPythonPath()
		{
			QString relative = QStringLiteral("playtest/.venv");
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
		static const QRegularExpression pattern(QStringLiteral("^[a-z0-9][a-z0-9-]{0,62}$"));
		return pattern.match(value).hasMatch();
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
		return loadJson(QFileInfo(file).absoluteFilePath(), true, error);
	}

	bool ProjectStore::loadLegacy(
		const QString& legacyFile, const QString& dataDirectory, QString* error
	)
	{
		const QString source = QFileInfo(legacyFile).absoluteFilePath();
		if (!loadJson(source, true, error))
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

	bool ProjectStore::loadJson(const QString& file, bool resolvePaths, QString* error)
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
			if (!project.m_repo.isEmpty() && resolvePaths)
			{
				project.m_repo = base.absoluteFilePath(project.m_repo);
				project.m_repo = QDir::cleanPath(project.m_repo);
			}
			project.m_prompt = projectObject.value(QLatin1String("prompt")).toString();
			projects.insert(it.key(), project);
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
		if (whisper.m_python.isEmpty())
		{
			whisper.m_python = defaultPythonPath();
		}
		else if (resolvePaths)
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
		const QJsonObject boundariesObject =
			root.value(QLatin1String("captureBoundaries")).toObject();
		for (auto it = boundariesObject.constBegin(); it != boundariesObject.constEnd(); ++it)
		{
			if (validId(it.key()) && it.value().isObject())
			{
				boundaries.insert(it.key(), CaptureBoundaryConfig::fromJson(it.value().toObject()));
			}
		}

		m_configPath = file;
		m_dataDirectory = base.absolutePath();
		const QJsonValue outputValue = root.value(QLatin1String("outputDir"));
		if (outputValue.isString() && resolvePaths)
		{
			m_outputDirectory = QDir::cleanPath(base.absoluteFilePath(outputValue.toString()));
		}
		else if (outputValue.isString())
		{
			m_outputDirectory = outputValue.toString();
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
		QSaveFile file(m_configPath);
		const QJsonDocument document(toJson());
		const QByteArray bytes = document.toJson(QJsonDocument::Indented);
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

	QJsonObject ProjectStore::toJson() const
	{
		QJsonObject root;
		root.insert(QStringLiteral("outputDir"), m_outputDirectory);
		if (!m_legacyOutputDirectory.isEmpty())
		{
			root.insert(QStringLiteral("legacyOutputDir"), m_legacyOutputDirectory);
		}
		QJsonObject projects;
		for (auto it = m_projects.constBegin(); it != m_projects.constEnd(); ++it)
		{
			QJsonObject project;
			project.insert(QStringLiteral("label"), it.value().m_label);
			if (!it.value().m_repo.isEmpty())
			{
				project.insert(QStringLiteral("repo"), it.value().m_repo);
			}
			if (!it.value().m_prompt.isEmpty())
			{
				project.insert(QStringLiteral("prompt"), it.value().m_prompt);
			}
			projects.insert(it.key(), project);
		}
		root.insert(QStringLiteral("projects"), projects);
		QJsonObject recording;
		recording.insert(QStringLiteral("ffmpeg"), m_recording.m_ffmpeg);
		recording.insert(QStringLiteral("windowsDevice"), m_recording.m_windowsDevice);
		recording.insert(QStringLiteral("linuxDevice"), m_recording.m_linuxDevice);
		if (!m_recording.m_audioDeviceId.isEmpty())
		{
			recording.insert(QStringLiteral("audioDevice"), m_recording.m_audioDeviceId);
		}
		recording.insert(QStringLiteral("maxSeconds"), m_recording.m_maxSeconds);
		root.insert(QStringLiteral("recording"), recording);
		QJsonObject screenshot;
		screenshot.insert(QStringLiteral("linuxTool"), m_screenshot.m_linuxTool);
		root.insert(QStringLiteral("screenshot"), screenshot);
		QJsonObject whisper;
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
			boundaries.insert(it.key(), it.value().toJson());
		}
		root.insert(QStringLiteral("captureBoundaries"), boundaries);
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

	void ProjectStore::clearBoundary(const QString& projectId)
	{
		m_boundaries.remove(projectId);
	}
} // namespace deck
