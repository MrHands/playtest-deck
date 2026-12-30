#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

#include "projectstore.hpp"
#include "speechruntime.hpp"

namespace deck
{
	namespace
	{
		QString readRuntimeVersion(const QString& runtimeRoot)
		{
			const QString manifestPath = SpeechRuntimeResolver::runtimeManifestPath(runtimeRoot);
			QFile file(manifestPath);
			if (!file.open(QIODevice::ReadOnly))
			{
				return QString();
			}
			const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
			return object.value(QLatin1String("version")).toString();
		}

		QString firstExisting(const QStringList& candidates)
		{
			for (const QString& candidate : candidates)
			{
				if (!candidate.isEmpty() && QFileInfo::exists(candidate))
				{
					return QDir::cleanPath(QFileInfo(candidate).absoluteFilePath());
				}
			}
			return QString();
		}

		bool environmentEnabled(const char* name)
		{
			const QString value = qEnvironmentVariable(name).trimmed().toLower();
			return value == QStringLiteral("1") || value == QStringLiteral("true") ||
				value == QStringLiteral("yes") || value == QStringLiteral("on");
		}
	} // namespace

	bool SpeechRuntime::isValid() const
	{
		return m_state != State::Missing && !m_python.isEmpty() && !m_script.isEmpty() &&
			QFileInfo::exists(m_python) && QFileInfo::exists(m_script);
	}

	QString SpeechRuntime::stateName() const
	{
		switch (m_state)
		{
		case State::Installed:
			return QStringLiteral("installed");
		case State::Developer:
			return QStringLiteral("developer");
		case State::Missing:
		default:
			return QStringLiteral("missing");
		}
	}

	QString SpeechRuntime::describe() const
	{
		if (m_state == State::Missing)
		{
			return m_error.isEmpty() ? QStringLiteral("Local transcription runtime is missing")
									 : m_error;
		}
		return QStringLiteral("%1 runtime %2: %3 with %4")
			.arg(
				stateName(),
				m_version.isEmpty() ? QStringLiteral("(unversioned)") : m_version,
				QDir::toNativeSeparators(m_python),
				QDir::toNativeSeparators(m_script)
			);
	}

	QString SpeechRuntimeResolver::installedRuntimeRoot(const QString& applicationDirectory)
	{
		return QDir::cleanPath(
			QDir(applicationDirectory)
				.absoluteFilePath(QStringLiteral("../share/playtest-deck/worker-runtime"))
		);
	}

	QString SpeechRuntimeResolver::installedWorkerScript(const QString& applicationDirectory)
	{
		return QDir::cleanPath(
			QDir(applicationDirectory)
				.absoluteFilePath(QStringLiteral("../share/playtest-deck/worker.py"))
		);
	}

	QString SpeechRuntimeResolver::runtimeManifestPath(const QString& runtimeRoot)
	{
		return QDir(runtimeRoot).filePath(QStringLiteral("runtime.json"));
	}

	QString SpeechRuntimeResolver::developerModeEnvironment()
	{
		return QStringLiteral("PLAYTEST_DEVELOPER_MODE");
	}

	bool SpeechRuntimeResolver::isLegacyAutoPython(const QString& python)
	{
		if (python.isEmpty())
		{
			return false;
		}
		const QString venv = QDir::cleanPath(ProjectStore::defaultWorkerVenvDirectory());
		const QString normalized = QDir::cleanPath(QFileInfo(python).absoluteFilePath());
#ifdef Q_OS_WIN
		const QString expected = QDir(venv).filePath(QStringLiteral("Scripts/python.exe"));
#else
		const QString expected = QDir(venv).filePath(QStringLiteral("bin/python"));
#endif
		return normalized.compare(QDir::cleanPath(expected), Qt::CaseInsensitive) == 0;
	}

	SpeechRuntime SpeechRuntimeResolver::resolve(const SpeechRuntimeOptions& options)
	{
		SpeechRuntime runtime;
		const QString appDir = options.m_applicationDirectory;
		const QString workingDir = options.m_workingDirectory;
		const bool developerMode =
			options.m_developerMode || environmentEnabled("PLAYTEST_DEVELOPER_MODE");

		const QString installedScript = installedWorkerScript(appDir);
		const QString runtimeRoot = installedRuntimeRoot(appDir);
		const QString installedPython = firstExisting(
#ifdef Q_OS_WIN
			{
				QDir(runtimeRoot).filePath(QStringLiteral("python.exe")),
					QDir(runtimeRoot).filePath(QStringLiteral("Scripts/python.exe")),
					QDir(appDir).filePath(
						QStringLiteral("../lib/playtest-deck/venv/Scripts/python.exe")
					)
			}
#else
			{QDir(runtimeRoot).filePath(QStringLiteral("bin/python")),
			 QDir(runtimeRoot).filePath(QStringLiteral("bin/python3")),
			 QDir(appDir).filePath(QStringLiteral("../lib/playtest-deck/venv/bin/python"))}
#endif
		);
		const QString bundledScript =
			firstExisting({QDir(runtimeRoot).filePath(QStringLiteral("worker.py")), installedScript}
			);

		const QString envPython = qEnvironmentVariable("PLAYTEST_WORKER_PYTHON").trimmed();
		const QString envScript = qEnvironmentVariable("PLAYTEST_WORKER").trimmed();
		if (!envScript.isEmpty() && !QFileInfo::exists(envScript))
		{
			runtime.m_error = QStringLiteral("Configured worker override script was not found: ") +
				QDir::toNativeSeparators(envScript);
			return runtime;
		}
		const QString scriptOverride = !envScript.isEmpty()
			? QDir::cleanPath(QFileInfo(envScript).absoluteFilePath())
			: QString();
		if (!envPython.isEmpty())
		{
			if (!QFileInfo::exists(envPython))
			{
				runtime.m_error =
					QStringLiteral("Configured worker override Python was not found: ") +
					QDir::toNativeSeparators(envPython);
				return runtime;
			}
			const QString script = !scriptOverride.isEmpty() ? scriptOverride : bundledScript;
			if (script.isEmpty())
			{
				runtime.m_error = QStringLiteral(
					"Worker script is missing; set PLAYTEST_WORKER to the worker script path"
				);
				return runtime;
			}
			runtime.m_state = SpeechRuntime::State::Developer;
			runtime.m_python = QDir::cleanPath(QFileInfo(envPython).absoluteFilePath());
			runtime.m_script = script;
			runtime.m_version = QStringLiteral("override");
			return runtime;
		}

		const QString configuredPython = options.m_configuredPython.trimmed();
		const bool legacyAuto = isLegacyAutoPython(configuredPython);
		if (!configuredPython.isEmpty() && !legacyAuto)
		{
			const QString normalized =
				QDir::cleanPath(QFileInfo(configuredPython).absoluteFilePath());
			if (!QFileInfo::exists(normalized))
			{
				runtime.m_error = QStringLiteral("Configured worker Python was not found: ") +
					QDir::toNativeSeparators(normalized);
				return runtime;
			}
			QString script = scriptOverride;
			if (script.isEmpty())
			{
				script = bundledScript;
			}
			if (script.isEmpty() && developerMode)
			{
				script =
					firstExisting({QDir(workingDir).filePath(QStringLiteral("playtest/worker.py"))}
					);
			}
			if (script.isEmpty())
			{
				runtime.m_error = QStringLiteral(
					"Worker script is missing; set PLAYTEST_WORKER or install a packaged runtime"
				);
				return runtime;
			}
			runtime.m_state = SpeechRuntime::State::Developer;
			runtime.m_python = normalized;
			runtime.m_script = script;
			runtime.m_version = QStringLiteral("custom");
			return runtime;
		}

		if (QDir(runtimeRoot).exists() || !installedPython.isEmpty())
		{
			if (installedPython.isEmpty() || bundledScript.isEmpty())
			{
				runtime.m_error =
					QStringLiteral("Installed worker runtime is incomplete: missing %1")
						.arg(
							installedPython.isEmpty() ? QStringLiteral("worker interpreter")
													  : QStringLiteral("worker script")
						);
				return runtime;
			}
			runtime.m_state = SpeechRuntime::State::Installed;
			runtime.m_python = installedPython;
			runtime.m_script = scriptOverride.isEmpty() ? bundledScript : scriptOverride;
			runtime.m_root = runtimeRoot;
			runtime.m_version = readRuntimeVersion(runtimeRoot);
			if (runtime.m_version.isEmpty() &&
				installedPython.contains(QStringLiteral("lib/playtest-deck/venv")))
			{
				runtime.m_version = QStringLiteral("flatpak");
			}
			return runtime;
		}

		if (developerMode)
		{
			QString script = !scriptOverride.isEmpty()
				? scriptOverride
				: firstExisting({QDir(workingDir).filePath(QStringLiteral("playtest/worker.py"))});
			const QString devPython = firstExisting(
#ifdef Q_OS_WIN
				{
					QDir(workingDir).filePath(QStringLiteral("playtest/.venv/Scripts/python.exe")),
						QDir(appDir).filePath(QStringLiteral("playtest/.venv/Scripts/python.exe"))
				}
#else
				{QDir(workingDir).filePath(QStringLiteral("playtest/.venv/bin/python")),
				 QDir(appDir).filePath(QStringLiteral("playtest/.venv/bin/python"))}
#endif
			);
			if (!devPython.isEmpty() && !script.isEmpty())
			{
				runtime.m_state = SpeechRuntime::State::Developer;
				runtime.m_python = devPython;
				runtime.m_script = script;
				runtime.m_version = QStringLiteral("developer");
				return runtime;
			}
			runtime.m_error = QStringLiteral(
				"Developer mode could not find playtest/.venv and playtest/worker.py from the "
				"working directory"
			);
			if (legacyAuto)
			{
				runtime.m_legacyAutoPath = true;
			}
			return runtime;
		}

		if (legacyAuto)
		{
			runtime.m_legacyAutoPath = true;
			runtime.m_error = QStringLiteral(
				"The old automatic worker-venv path is missing; install local transcription or "
				"choose a compatible custom interpreter"
			);
			return runtime;
		}
		if (!scriptOverride.isEmpty())
		{
			runtime.m_state = SpeechRuntime::State::Developer;
			runtime.m_script = scriptOverride;
			runtime.m_version = QStringLiteral("override-script");
			runtime.m_error =
				QStringLiteral("Worker script override is set but the worker interpreter is missing"
				);
			return runtime;
		}
		runtime.m_error = QStringLiteral(
			"Local transcription runtime is not installed; use Settings to install it or enable "
			"explicit developer mode"
		);
		return runtime;
	}
} // namespace deck
