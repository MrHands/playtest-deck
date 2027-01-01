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
		constexpr int c_maxDevelopmentSearchDepth = 8;

		struct DevelopmentDetection
		{
			bool m_found = false;
			QString m_shareRoot;
			QString m_buildDirectory;
			QString m_sourceDirectory;
			QString m_runtimeDirectory;
		};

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

		QString cleanAbsolutePath(const QString& path)
		{
			if (path.trimmed().isEmpty())
			{
				return QString();
			}
			return QDir::cleanPath(QFileInfo(path.trimmed()).absoluteFilePath());
		}

		QString optionalAbsolutePath(const QString& path)
		{
			if (path.trimmed().isEmpty())
			{
				return QString();
			}
			return cleanAbsolutePath(path);
		}

		QString cmakeCacheValue(const QString& cachePath, const QString& key)
		{
			QFile file(cachePath);
			if (!file.open(QIODevice::ReadOnly))
			{
				return QString();
			}
			const QString prefix = key + QLatin1Char(':');
			while (!file.atEnd())
			{
				const QString line = QString::fromUtf8(file.readLine()).trimmed();
				if (line.startsWith(prefix))
				{
					const int separator = line.indexOf(QLatin1Char('='));
					if (separator >= 0)
					{
						return line.mid(separator + 1).trimmed();
					}
				}
			}
			return QString();
		}

		QString inferSourceDirectory(const QString& buildDirectory)
		{
			if (buildDirectory.isEmpty())
			{
				return QString();
			}
			const QString cachePath =
				QDir(buildDirectory).filePath(QStringLiteral("CMakeCache.txt"));
			if (QFileInfo::exists(cachePath))
			{
				const QString home =
					cmakeCacheValue(cachePath, QStringLiteral("CMAKE_HOME_DIRECTORY"));
				if (!home.isEmpty())
				{
					return cleanAbsolutePath(home);
				}
			}
			const QString parent = QFileInfo(buildDirectory).absolutePath();
			const QStringList candidates = {
				buildDirectory,
				parent,
			};
			for (const QString& candidate : candidates)
			{
				if (!candidate.isEmpty() &&
					QFileInfo::exists(QDir(candidate).filePath(QStringLiteral("worker/worker.py"))))
				{
					return cleanAbsolutePath(candidate);
				}
			}
			return QString();
		}

		bool findBuildTree(
			const QString& applicationDirectory, QString* buildDirectory, QString* sourceDirectory
		)
		{
			if (applicationDirectory.isEmpty())
			{
				return false;
			}
			QDir directory(cleanAbsolutePath(applicationDirectory));
			for (int depth = 0; depth < c_maxDevelopmentSearchDepth; ++depth)
			{
				const QString cachePath = directory.filePath(QStringLiteral("CMakeCache.txt"));
				if (QFileInfo::exists(cachePath))
				{
					const QString home =
						cmakeCacheValue(cachePath, QStringLiteral("CMAKE_HOME_DIRECTORY"));
					const QString project =
						cmakeCacheValue(cachePath, QStringLiteral("CMAKE_PROJECT_NAME"));
					if (!home.isEmpty() &&
						(project.compare(QStringLiteral("PlaytestDeck"), Qt::CaseInsensitive) ==
							 0 ||
						 QFileInfo::exists(QDir(home).filePath(QStringLiteral("worker/worker.py")))
						))
					{
						*buildDirectory = cleanAbsolutePath(directory.absolutePath());
						*sourceDirectory = cleanAbsolutePath(home);
						return true;
					}
				}
				if (QFileInfo::exists(
						directory.filePath(QStringLiteral("native/playtest-deck-manifest.json"))
					))
				{
					*buildDirectory = cleanAbsolutePath(directory.absolutePath());
					*sourceDirectory = inferSourceDirectory(*buildDirectory);
					return true;
				}
				if (directory.dirName() == QStringLiteral("native") &&
					QFileInfo::exists(
						directory.filePath(QStringLiteral("playtest-deck-manifest.json"))
					))
				{
					*buildDirectory = cleanAbsolutePath(directory.absoluteFilePath(".."));
					*sourceDirectory = inferSourceDirectory(*buildDirectory);
					return true;
				}
				if (!directory.cdUp())
				{
					break;
				}
			}
			return false;
		}

		bool looksLikeDevelopmentShare(const QString& shareRoot)
		{
			if (shareRoot.isEmpty() || !QDir(shareRoot).exists())
			{
				return false;
			}
			const QDir share(shareRoot);
			return QFileInfo::exists(share.filePath(QStringLiteral("development-layout.json"))) ||
				QFileInfo::exists(share.filePath(QStringLiteral("worker.py"))) ||
				QFileInfo::exists(share.filePath(QStringLiteral("model-manifest.json"))) ||
				QFileInfo::exists(
					   share.filePath(QStringLiteral("fixtures/speech/transcription-check.wav"))
				);
		}

		bool readDevelopmentMarker(const QString& shareRoot, DevelopmentDetection& detection)
		{
			const QString markerPath =
				QDir(shareRoot).filePath(QStringLiteral("development-layout.json"));
			QFile file(markerPath);
			if (!file.open(QIODevice::ReadOnly))
			{
				return false;
			}
			const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
			if (!document.isObject())
			{
				return false;
			}
			const QJsonObject object = document.object();
			if (object.value(QLatin1String("format")).toString() !=
				QStringLiteral("playtest-deck-development-layout"))
			{
				return false;
			}
			detection.m_found = true;
			detection.m_shareRoot = cleanAbsolutePath(shareRoot);
			detection.m_sourceDirectory =
				optionalAbsolutePath(object.value(QLatin1String("sourceDirectory")).toString());
			detection.m_buildDirectory =
				optionalAbsolutePath(object.value(QLatin1String("buildDirectory")).toString());
			detection.m_runtimeDirectory =
				optionalAbsolutePath(object.value(QLatin1String("runtimeDirectory")).toString());
			if (detection.m_buildDirectory.isEmpty())
			{
				detection.m_buildDirectory =
					cleanAbsolutePath(QDir(shareRoot).absoluteFilePath(QStringLiteral("../..")));
			}
			if (detection.m_sourceDirectory.isEmpty())
			{
				detection.m_sourceDirectory = inferSourceDirectory(detection.m_buildDirectory);
			}
			if (detection.m_runtimeDirectory.isEmpty() && !detection.m_buildDirectory.isEmpty())
			{
				detection.m_runtimeDirectory =
					QDir(detection.m_buildDirectory).filePath(QStringLiteral("worker-runtime"));
			}
			return true;
		}

		DevelopmentDetection detectDevelopmentLayout(const QString& applicationDirectory)
		{
			DevelopmentDetection detection;
			if (applicationDirectory.isEmpty())
			{
				return detection;
			}
			const QString appDir = cleanAbsolutePath(applicationDirectory);
			const QString immediateShare =
				cleanAbsolutePath(QDir(appDir).filePath(QStringLiteral("../share/playtest-deck")));
			const bool packagedImmediate =
				QFileInfo::exists(QDir(immediateShare).filePath(QStringLiteral("manifest.json"))) ||
				QDir(QDir(immediateShare).filePath(QStringLiteral("worker-runtime"))).exists();
			if (packagedImmediate)
			{
				return detection;
			}

			QDir ancestor(appDir);
			ancestor.cdUp();
			for (int depth = 0; depth < c_maxDevelopmentSearchDepth; ++depth)
			{
				if (ancestor.absolutePath().isEmpty())
				{
					break;
				}
				const QString candidate =
					cleanAbsolutePath(ancestor.filePath(QStringLiteral("share/playtest-deck")));
				if (readDevelopmentMarker(candidate, detection))
				{
					return detection;
				}
				if (looksLikeDevelopmentShare(candidate))
				{
					detection.m_found = true;
					detection.m_shareRoot = candidate;
					detection.m_buildDirectory =
						cleanAbsolutePath(QDir(candidate).absoluteFilePath(QStringLiteral("../.."))
						);
					detection.m_sourceDirectory = inferSourceDirectory(detection.m_buildDirectory);
					detection.m_runtimeDirectory =
						QDir(detection.m_buildDirectory).filePath(QStringLiteral("worker-runtime"));
					return detection;
				}
				if (!ancestor.cdUp())
				{
					break;
				}
			}

			QString buildDirectory;
			QString sourceDirectory;
			if (findBuildTree(appDir, &buildDirectory, &sourceDirectory))
			{
				detection.m_found = true;
				detection.m_buildDirectory = buildDirectory;
				detection.m_sourceDirectory = sourceDirectory;
				detection.m_shareRoot =
					QDir(buildDirectory).filePath(QStringLiteral("share/playtest-deck"));
				detection.m_runtimeDirectory =
					QDir(buildDirectory).filePath(QStringLiteral("worker-runtime"));
			}
			return detection;
		}

		SpeechRuntime resolveDevelopment(const SpeechLayout& layout, const QString& scriptOverride)
		{
			SpeechRuntime runtime;
			const QString runtimeRoot = layout.m_runtimeDirectory;
			const QString privatePython = firstExisting(
#ifdef Q_OS_WIN
				{
					QDir(runtimeRoot).filePath(QStringLiteral("python.exe")),
						QDir(runtimeRoot).filePath(QStringLiteral("Scripts/python.exe"))
				}
#else
				{QDir(runtimeRoot).filePath(QStringLiteral("bin/python")),
				 QDir(runtimeRoot).filePath(QStringLiteral("bin/python3"))}
#endif
			);
			const QString privateScript = firstExisting(
				{QDir(runtimeRoot).filePath(QStringLiteral("worker.py")), layout.m_workerScript}
			);
			if (!privatePython.isEmpty() && !privateScript.isEmpty())
			{
				runtime.m_state = SpeechRuntime::State::Developer;
				runtime.m_python = privatePython;
				runtime.m_script = scriptOverride.isEmpty() ? privateScript : scriptOverride;
				runtime.m_root = cleanAbsolutePath(runtimeRoot);
				runtime.m_version = readRuntimeVersion(runtimeRoot);
				if (runtime.m_version.isEmpty())
				{
					runtime.m_version = QStringLiteral("developer");
				}
				runtime.m_discoveryMethod = QStringLiteral("development-private-runtime");
			}
			else if (!layout.m_sourceDirectory.isEmpty())
			{
				const QString sourceDir = layout.m_sourceDirectory;
				const QString venvRoot = QDir(sourceDir).filePath(QStringLiteral("worker/.venv"));
				const QString venvPython = firstExisting(
#ifdef Q_OS_WIN
					{ QDir(venvRoot).filePath(QStringLiteral("Scripts/python.exe")) }
#else
					{QDir(venvRoot).filePath(QStringLiteral("bin/python")),
					 QDir(venvRoot).filePath(QStringLiteral("bin/python3"))}
#endif
				);
				const QString venvScript = firstExisting(
					{layout.m_workerScript,
					 QDir(sourceDir).filePath(QStringLiteral("worker/worker.py"))}
				);
				if (!venvPython.isEmpty() && !venvScript.isEmpty())
				{
					runtime.m_state = SpeechRuntime::State::Developer;
					runtime.m_python = venvPython;
					runtime.m_script = scriptOverride.isEmpty() ? venvScript : scriptOverride;
					runtime.m_root = cleanAbsolutePath(venvRoot);
					runtime.m_version = QStringLiteral("developer");
					runtime.m_discoveryMethod = QStringLiteral("development-venv");
				}
			}

			QStringList missing;
			if (!runtime.isValid())
			{
				missing.append(QStringLiteral("worker runtime"));
			}
			if (!QFileInfo::exists(layout.m_workerScript))
			{
				missing.append(QStringLiteral("worker script"));
			}
			if (!QFileInfo::exists(layout.m_modelManifest))
			{
				missing.append(QStringLiteral("model manifest"));
			}
			if (!QFileInfo::exists(layout.m_speechFixture))
			{
				missing.append(QStringLiteral("speech fixture"));
			}
			runtime.m_missingComponents = missing;
			if (!missing.isEmpty())
			{
				runtime.m_recoveryCommand =
					SpeechRuntimeResolver::recoveryCommand(layout.m_buildDirectory);
			}
			if (!runtime.isValid())
			{
				runtime.m_state = SpeechRuntime::State::Missing;
				runtime.m_discoveryMethod = QStringLiteral("development-layout");
				const QString reason = QDir(runtimeRoot).exists()
					? QStringLiteral("Development private worker runtime is incomplete")
					: QStringLiteral("Development worker runtime is not installed");
				runtime.m_error = reason + QStringLiteral(". Missing components: ") +
					missing.join(QStringLiteral(", "));
				if (!runtime.m_recoveryCommand.isEmpty())
				{
					runtime.m_error += QStringLiteral(". Run: ") + runtime.m_recoveryCommand;
				}
				return runtime;
			}
			if (!missing.isEmpty())
			{
				runtime.m_error = QStringLiteral("Development build is missing: ") +
					missing.join(QStringLiteral(", "));
				if (!runtime.m_recoveryCommand.isEmpty())
				{
					runtime.m_error += QStringLiteral(". Run: ") + runtime.m_recoveryCommand;
				}
			}
			return runtime;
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

	QString SpeechRuntime::discoveryName() const
	{
		return m_discoveryMethod.isEmpty() ? QStringLiteral("none") : m_discoveryMethod;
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

	QString SpeechRuntimeResolver::recoveryCommand(const QString& buildDirectory)
	{
		if (buildDirectory.trimmed().isEmpty())
		{
			return QStringLiteral("cmake --build --preset dev --target setup-development-runtime");
		}
		return QStringLiteral("cmake --build \"%1\" --target setup-development-runtime")
			.arg(QDir::toNativeSeparators(cleanAbsolutePath(buildDirectory)));
	}

	SpeechLayout SpeechRuntimeResolver::layout(const QString& applicationDirectory)
	{
		SpeechLayout result;
		if (!applicationDirectory.isEmpty())
		{
			const QString appDir = cleanAbsolutePath(applicationDirectory);
			result.m_shareRoot =
				cleanAbsolutePath(QDir(appDir).filePath(QStringLiteral("../share/playtest-deck")));
			result.m_runtimeDirectory =
				QDir(result.m_shareRoot).filePath(QStringLiteral("worker-runtime"));
			const DevelopmentDetection development = detectDevelopmentLayout(appDir);
			if (development.m_found)
			{
				result.m_development = true;
				result.m_shareRoot = development.m_shareRoot;
				result.m_buildDirectory = development.m_buildDirectory;
				result.m_sourceDirectory = development.m_sourceDirectory;
				result.m_runtimeDirectory = development.m_runtimeDirectory;
			}
		}
		if (!result.m_shareRoot.isEmpty())
		{
			result.m_workerScript = QDir(result.m_shareRoot).filePath(QStringLiteral("worker.py"));
			result.m_modelManifest =
				QDir(result.m_shareRoot).filePath(QStringLiteral("model-manifest.json"));
			result.m_speechFixture =
				QDir(result.m_shareRoot)
					.filePath(QStringLiteral("fixtures/speech/transcription-check.wav"));
		}
		return result;
	}

	QString SpeechRuntimeResolver::defaultModelManifestPath(const QString& applicationDirectory)
	{
		return QDir::cleanPath(layout(applicationDirectory).m_modelManifest);
	}

	QString SpeechRuntimeResolver::defaultSpeechFixturePath(const QString& applicationDirectory)
	{
		return QDir::cleanPath(layout(applicationDirectory).m_speechFixture);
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
		const SpeechLayout resolvedLayout = layout(appDir);
		const bool developmentLayout = resolvedLayout.m_development;

		const QString installedScript = resolvedLayout.m_workerScript;
		const QString runtimeRoot = resolvedLayout.m_runtimeDirectory;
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
			runtime.m_discoveryMethod = QStringLiteral("environment-override");
			runtime.m_missingComponents.append(QStringLiteral("worker script"));
			runtime.m_error = QStringLiteral("Configured worker override script was not found: ") +
				QDir::toNativeSeparators(envScript);
			return runtime;
		}
		const QString scriptOverride = !envScript.isEmpty()
			? QDir::cleanPath(QFileInfo(envScript).absoluteFilePath())
			: QString();
		if (!envPython.isEmpty())
		{
			runtime.m_discoveryMethod = QStringLiteral("environment-override");
			if (!QFileInfo::exists(envPython))
			{
				runtime.m_missingComponents.append(QStringLiteral("worker interpreter"));
				runtime.m_error =
					QStringLiteral("Configured worker override Python was not found: ") +
					QDir::toNativeSeparators(envPython);
				return runtime;
			}
			const QString script = !scriptOverride.isEmpty() ? scriptOverride : bundledScript;
			if (script.isEmpty())
			{
				runtime.m_missingComponents.append(QStringLiteral("worker script"));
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
			runtime.m_discoveryMethod = QStringLiteral("configured-python");
			const QString normalized =
				QDir::cleanPath(QFileInfo(configuredPython).absoluteFilePath());
			if (!QFileInfo::exists(normalized))
			{
				runtime.m_missingComponents.append(QStringLiteral("worker interpreter"));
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
					firstExisting({QDir(workingDir).filePath(QStringLiteral("worker/worker.py"))});
			}
			if (script.isEmpty())
			{
				runtime.m_missingComponents.append(QStringLiteral("worker script"));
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

		if (developmentLayout)
		{
			return resolveDevelopment(resolvedLayout, scriptOverride);
		}

		if (QDir(runtimeRoot).exists() || !installedPython.isEmpty())
		{
			if (installedPython.isEmpty() || bundledScript.isEmpty())
			{
				runtime.m_discoveryMethod = QStringLiteral("packaged");
				if (installedPython.isEmpty())
				{
					runtime.m_missingComponents.append(QStringLiteral("worker interpreter"));
				}
				if (bundledScript.isEmpty())
				{
					runtime.m_missingComponents.append(QStringLiteral("worker script"));
				}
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
			runtime.m_discoveryMethod = QStringLiteral("packaged");
			return runtime;
		}

		if (developerMode)
		{
			QString script = !scriptOverride.isEmpty()
				? scriptOverride
				: firstExisting({QDir(workingDir).filePath(QStringLiteral("worker/worker.py"))});
			const QString devPython = firstExisting(
#ifdef Q_OS_WIN
				{
					QDir(workingDir).filePath(QStringLiteral("worker/.venv/Scripts/python.exe")),
						QDir(appDir).filePath(QStringLiteral("worker/.venv/Scripts/python.exe"))
				}
#else
				{QDir(workingDir).filePath(QStringLiteral("worker/.venv/bin/python")),
				 QDir(appDir).filePath(QStringLiteral("worker/.venv/bin/python"))}
#endif
			);
			if (!devPython.isEmpty() && !script.isEmpty())
			{
				runtime.m_state = SpeechRuntime::State::Developer;
				runtime.m_python = devPython;
				runtime.m_script = script;
				runtime.m_version = QStringLiteral("developer");
				runtime.m_discoveryMethod = QStringLiteral("developer-working-directory");
				return runtime;
			}
			runtime.m_discoveryMethod = QStringLiteral("developer-working-directory");
			runtime.m_missingComponents.append(QStringLiteral("worker runtime"));
			runtime.m_error = QStringLiteral(
				"Developer mode could not find worker/.venv and worker/worker.py from the "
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
			runtime.m_discoveryMethod = QStringLiteral("environment-override");
			runtime.m_missingComponents.append(QStringLiteral("worker interpreter"));
			runtime.m_error =
				QStringLiteral("Worker script override is set but the worker interpreter is missing"
				);
			return runtime;
		}
		runtime.m_discoveryMethod = QStringLiteral("none");
		runtime.m_error = QStringLiteral(
			"Local transcription runtime is not installed; use Settings to install it or enable "
			"explicit developer mode"
		);
		return runtime;
	}
} // namespace deck
