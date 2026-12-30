#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QVector>
#include <functional>
#include <optional>

#include "projectstore.hpp"
#include "speechruntime.hpp"

class QCryptographicHash;
class QNetworkAccessManager;
class QNetworkReply;
class QSaveFile;
class QTimer;

namespace deck
{
	struct SpeechModelFile
	{
		QString m_path;
		QString m_url;
		qint64 m_size = 0;
		QString m_sha256;
	};

	struct SpeechModelEntry
	{
		QString m_id;
		QString m_displayName;
		QString m_description;
		QString m_revision;
		QString m_repository;
		qint64 m_downloadBytes = 0;
		qint64 m_storageBytes = 0;
		QVector<SpeechModelFile> m_files;
	};

	struct SpeechModelStatus
	{
		enum class State
		{
			Unknown,
			Missing,
			Incomplete,
			Present,
			Invalid
		};
		State m_state = State::Unknown;
		QString m_modelId;
		QString m_revision;
		QString m_directory;
		qint64 m_bytesOnDisk = 0;
		bool m_reusedCache = false;
		QString m_error;
		QString stateName() const;
	};

	class SpeechModelManager : public QObject
	{
		Q_OBJECT
	public:
		SpeechModelManager(
			const QString& cacheRoot, const QString& manifestPath, QObject* parent = nullptr
		);
		~SpeechModelManager() override;

		static QString defaultManifestPath(const QString& applicationDirectory);
		static QString defaultCacheRoot();

		bool reloadCatalog(QString* error = nullptr);
		const QVector<SpeechModelEntry>& models() const;
		std::optional<SpeechModelEntry> model(const QString& id) const;
		QString cacheRoot() const;
		QString manifestPath() const;
		SpeechModelStatus status(const QString& modelId) const;
		bool verifyModel(const QString& modelId, QString* error = nullptr) const;
		bool verifyDirectory(
			const SpeechModelEntry& entry, const QString& directory, QString* error = nullptr
		) const;
		QStringList candidateDirectories(const SpeechModelEntry& entry) const;
		void install(const QString& modelId, std::function<void(bool, const QString&)> done);
		void cancel();
		bool isInstalling() const;
		bool importLocalFolder(
			const QString& modelId, const QString& sourceFolder, QString* error = nullptr
		);

	signals:
		void installProgress(qint64 received, qint64 total);
		void installStage(const QString& stage);
		void installFinished(bool ok, const QString& error);
		void modelChanged();

	private:
		void startNextFile();
		void beginFileDownload();
		void appendFileChunk(const QByteArray& chunk);
		void finishFileDownload(bool ok, const QString& error);
		void completeInstall();
		void failInstall(const QString& error);
		void cleanupStaging();
		bool activatePreparedDirectory(const QString& stage, const QString& target, QString* error);

		QString m_cacheRoot;
		QString m_manifestPath;
		QVector<SpeechModelEntry> m_models;
		QNetworkAccessManager* m_network = nullptr;
		QTimer* m_timeout = nullptr;
		QNetworkReply* m_reply = nullptr;
		QSaveFile* m_file = nullptr;
		QCryptographicHash* m_hasher = nullptr;
		std::function<void(bool, const QString&)> m_done;
		QString m_installModelId;
		QString m_stageDirectory;
		int m_fileIndex = 0;
		qint64 m_totalBytes = 0;
		qint64 m_bytesReceived = 0;
		qint64 m_currentFileBytes = 0;
		bool m_installing = false;
		bool m_cancelled = false;
		bool m_failed = false;
		QByteArray m_currentHash;
	};

	class SpeechSetupController : public QObject
	{
		Q_OBJECT
	public:
		enum class State
		{
			WorkerMissing,
			RuntimeReadyModelAbsent,
			Installing,
			ModelPresent,
			Verifying,
			Ready,
			Failed
		};

		SpeechSetupController(
			ProjectStore* projects, SpeechModelManager* models, QObject* parent = nullptr
		);
		~SpeechSetupController() override;

		void setApplicationDirectory(const QString& directory);
		void setWorkingDirectory(const QString& directory);
		void setFixturePath(const QString& path);
		void setExpectedPhrase(const QString& phrase);
		void setProbeTimeoutMs(int timeoutMs);

		State state() const;
		QString stateName() const;
		QString summary() const;
		QString details() const;
		QStringList logs() const;
		SpeechRuntime runtime() const;
		SpeechModelStatus modelStatus() const;
		QString selectedModelId() const;
		std::optional<SpeechModelEntry> selectedModel() const;
		bool canTranscribe() const;
		QString resolvedModelPath() const;
		QString modelCacheRoot() const;
		bool isInstalling() const;
		bool isVerifying() const;
		QString lastError() const;
		QString defaultFixturePath() const;
		QString redactedDetails() const;

		bool startInstall();
		bool restoreModelInstallation();
		void cancelInstall();
		bool verifyOffline();
		bool importLocalModel(const QString& folder);
		void refresh();
		void appendLog(const QString& line);

	signals:
		void stateChanged();
		void installProgress(qint64 received, qint64 total);
		void logAppended(const QString& line);
		void probeFinished(bool ok, const QString& error, const QString& details);
		void workerConfigurationChanged();

	private:
		void setState(State state, const QString& summary, const QString& details = QString());
		QString redact(QString text) const;
		void handleProbeFinished(int exitCode, QProcess::ExitStatus status);
		void failProbe(const QString& error, const QString& details);
		QString runtimeKey() const;

		ProjectStore* m_projects;
		SpeechModelManager* m_models;
		QString m_applicationDirectory;
		QString m_workingDirectory;
		QString m_fixturePath;
		QString m_expectedPhrase = QStringLiteral("The quick brown fox jumps over the lazy dog");
		int m_probeTimeoutMs = 120000;
		State m_state = State::WorkerMissing;
		QString m_summary;
		QString m_details;
		QStringList m_logs;
		SpeechRuntime m_runtime;
		SpeechModelStatus m_modelStatus;
		QProcess* m_probeProcess = nullptr;
		QTimer* m_probeTimer = nullptr;
		QByteArray m_probeStdout;
		QByteArray m_probeStderr;
		QString m_verifiedRuntimeKey;
		QString m_verifiedModelId;
		QString m_verifiedDirectory;
		QString m_verifiedRevision;
		QString m_lastConfigurationKey;
		bool m_installing = false;
		bool m_verifying = false;
		bool m_verifyAfterInstall = false;
	};
} // namespace deck
