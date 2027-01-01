#pragma once

#include <QJsonObject>
#include <QMap>
#include <QRect>
#include <QSet>
#include <QString>
#include <QStringList>
#include <functional>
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
		using AtomicWriter =
			std::function<bool(const QString& path, const QByteArray& bytes, QString* error)>;

		static bool validId(const QString& value);
		static bool isReservedId(const QString& value);
		static QString suggestId(const QString& label);
		static QString defaultDataDirectory();
		static QString defaultConfigPath(const QString& dataDirectory);
		static QString defaultWorkerVenvDirectory();

		void ensureDefaultProject();
		bool load(const QString& file, QString* error = nullptr);
		bool loadLegacy(
			const QString& legacyFile, const QString& dataDirectory, QString* error = nullptr
		);
		bool save(QString* error = nullptr) const;
		void setAtomicWriter(AtomicWriter writer);

		bool createProject(const ProjectConfig& project, QString* error = nullptr);
		bool updateProject(
			const ProjectConfig& project, bool clearBoundary = false, QString* error = nullptr
		);
		bool removeProject(const QString& id, QString* error = nullptr);
		bool updateWhisper(const WhisperConfig& whisper, QString* error = nullptr);
		bool updateRecording(const RecordingConfig& recording, QString* error = nullptr);
		QStringList retiredProjectIds() const;
		QSet<QString> ownedProjectIds() const;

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
		bool updateBoundary(
			const QString& projectId,
			const CaptureBoundaryConfig& boundary,
			QString* error = nullptr
		);
		bool clearBoundary(const QString& projectId, QString* error = nullptr);

	private:
		bool loadJson(const QString& file, QString* error);
		QJsonObject toJson() const;

		QString m_configPath;
		QString m_dataDirectory;
		QString m_outputDirectory;
		QString m_legacyOutputDirectory;
		QMap<QString, ProjectConfig> m_projects;
		QMap<QString, CaptureBoundaryConfig> m_boundaries;
		QMap<QString, QJsonObject> m_projectExtras;
		QMap<QString, QJsonObject> m_boundaryExtras;
		QJsonObject m_extraRoot;
		QStringList m_retiredIds;
		RecordingConfig m_recording;
		ScreenshotConfig m_screenshot;
		WhisperConfig m_whisper;
		AtomicWriter m_writer;
	};
} // namespace deck
