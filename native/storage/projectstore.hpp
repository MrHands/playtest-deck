#pragma once

#include <QJsonObject>
#include <QMap>
#include <QRect>
#include <QString>
#include <QStringList>
#include <optional>

namespace deck
{
	struct ProjectConfig
	{
		QString m_id;
		QString m_label;
		QString m_repo;
		QString m_prompt;
	};

	struct RecordingConfig
	{
		QString m_ffmpeg = QStringLiteral("ffmpeg");
		QString m_windowsDevice;
		QString m_linuxDevice = QStringLiteral("default");
		QString m_audioDeviceId;
		int m_maxSeconds = 600;
	};

	struct ScreenshotConfig
	{
		QString m_linuxTool = QStringLiteral("spectacle");
	};

	struct WhisperConfig
	{
		QString m_python;
		QString m_model = QStringLiteral("small");
		QString m_device = QStringLiteral("cpu");
		QString m_computeType = QStringLiteral("int8");
		QString m_language = QStringLiteral("auto");
		int m_cpuThreads = 4;
	};

	struct CaptureBoundaryConfig
	{
		QString m_sourceKind;
		QString m_sourceHint;
		int m_pixelWidth = 0;
		int m_pixelHeight = 0;
		double m_scale = 1.0;
		QRect m_rectangle;
		bool m_fullWindow = false;
		bool isValid() const;
		QJsonObject toJson() const;
		static CaptureBoundaryConfig fromJson(const QJsonObject& object);
	};

	class ProjectStore
	{
	public:
		static bool validId(const QString& value);
		static QString defaultDataDirectory();
		static QString defaultConfigPath(const QString& dataDirectory);
		static QString defaultWorkerVenvDirectory();

		void ensureDefaultProject();
		bool load(const QString& file, QString* error = nullptr);
		bool loadLegacy(
			const QString& legacyFile, const QString& dataDirectory, QString* error = nullptr
		);
		bool save(QString* error = nullptr) const;

		QString configPath() const;
		QString dataDirectory() const;
		QString outputDirectory() const;
		QString legacyOutputDirectory() const;
		const QMap<QString, ProjectConfig>& projects() const;
		std::optional<ProjectConfig> project(const QString& id) const;
		const RecordingConfig& recording() const;
		const ScreenshotConfig& screenshot() const;
		const WhisperConfig& whisper() const;
		const QMap<QString, CaptureBoundaryConfig>& boundaries() const;
		std::optional<CaptureBoundaryConfig> boundary(const QString& projectId) const;
		void setBoundary(const QString& projectId, const CaptureBoundaryConfig& boundary);
		void clearBoundary(const QString& projectId);

	private:
		bool loadJson(const QString& file, bool resolvePaths, QString* error);
		QJsonObject toJson() const;

		QString m_configPath;
		QString m_dataDirectory;
		QString m_outputDirectory;
		QString m_legacyOutputDirectory;
		QMap<QString, ProjectConfig> m_projects;
		QMap<QString, CaptureBoundaryConfig> m_boundaries;
		RecordingConfig m_recording;
		ScreenshotConfig m_screenshot;
		WhisperConfig m_whisper;
	};
} // namespace deck
