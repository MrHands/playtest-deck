#pragma once

#include <QString>
#include <QStringList>

namespace deck
{
	struct SpeechRuntime
	{
		enum class State
		{
			Missing,
			Installed,
			Developer
		};

		State m_state = State::Missing;
		QString m_python;
		QString m_script;
		QString m_root;
		QString m_version;
		QString m_error;
		QString m_discoveryMethod;
		QStringList m_missingComponents;
		QString m_recoveryCommand;
		bool m_legacyAutoPath = false;

		bool isValid() const;
		QString stateName() const;
		QString discoveryName() const;
		QString describe() const;
	};

	struct SpeechRuntimeOptions
	{
		QString m_applicationDirectory;
		QString m_workingDirectory;
		QString m_configuredPython;
		bool m_developerMode = false;
	};

	struct SpeechLayout
	{
		bool m_development = false;
		QString m_shareRoot;
		QString m_buildDirectory;
		QString m_sourceDirectory;
		QString m_runtimeDirectory;
		QString m_workerScript;
		QString m_modelManifest;
		QString m_speechFixture;
	};

	class SpeechRuntimeResolver
	{
	public:
		static SpeechRuntime resolve(const SpeechRuntimeOptions& options);
		static SpeechLayout layout(const QString& applicationDirectory);
		static QString defaultModelManifestPath(const QString& applicationDirectory);
		static QString defaultSpeechFixturePath(const QString& applicationDirectory);
		static QString recoveryCommand(const QString& buildDirectory);
		static bool isLegacyAutoPython(const QString& python);
		static QString installedRuntimeRoot(const QString& applicationDirectory);
		static QString installedWorkerScript(const QString& applicationDirectory);
		static QString runtimeManifestPath(const QString& runtimeRoot);
		static QString developerModeEnvironment();
	};
} // namespace deck
