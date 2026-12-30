#pragma once

#include <QString>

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
		bool m_legacyAutoPath = false;

		bool isValid() const;
		QString stateName() const;
		QString describe() const;
	};

	struct SpeechRuntimeOptions
	{
		QString m_applicationDirectory;
		QString m_workingDirectory;
		QString m_configuredPython;
		bool m_developerMode = false;
	};

	class SpeechRuntimeResolver
	{
	public:
		static SpeechRuntime resolve(const SpeechRuntimeOptions& options);
		static bool isLegacyAutoPython(const QString& python);
		static QString installedRuntimeRoot(const QString& applicationDirectory);
		static QString installedWorkerScript(const QString& applicationDirectory);
		static QString runtimeManifestPath(const QString& runtimeRoot);
		static QString developerModeEnvironment();
	};
} // namespace deck
