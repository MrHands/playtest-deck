#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFormLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QVBoxLayout>

#include "../audio/audiorecorder.hpp"
#include "../audio/workeradapter.hpp"
#include "diagnosticsdialog.hpp"
#include "launchergenerator.hpp"

DiagnosticsDialog::DiagnosticsDialog(
	deck::ProjectStore* projects,
	std::function<QString()> startupStatus,
	std::function<bool(bool, QString*)> startupToggle,
	QWidget* parent
)
	: QDialog(parent), m_projects(projects), m_startupStatus(std::move(startupStatus)),
	  m_startupToggle(std::move(startupToggle))
{
	setWindowTitle(QStringLiteral("Playtest Deck diagnostics"));
	resize(780, 640);
	auto* layout = new QVBoxLayout(this);
	auto* form = new QFormLayout;
	m_config = new QLabel;
	m_config->setWordWrap(true);
	m_worker = new QLabel;
	m_worker->setWordWrap(true);
	m_workerResult = new QLabel(QStringLiteral("Worker not checked"));
	m_devices = new QLabel;
	m_devices->setWordWrap(true);
	m_capture = new QLabel;
	m_capture->setWordWrap(true);
	m_launchers = new QLabel(QStringLiteral("MiraBox launchers not generated"));
	m_launchers->setWordWrap(true);
	m_startup = new QLabel;
	m_startup->setWordWrap(true);
	form->addRow(QStringLiteral("Configuration"), m_config);
	form->addRow(QStringLiteral("Worker"), m_worker);
	form->addRow(QStringLiteral("Worker check"), m_workerResult);
	form->addRow(QStringLiteral("Microphones"), m_devices);
	form->addRow(QStringLiteral("Capture / portal"), m_capture);
	form->addRow(QStringLiteral("MiraBox launchers"), m_launchers);
	form->addRow(QStringLiteral("Startup"), m_startup);
	layout->addLayout(form);
	auto* buttons = new QHBoxLayout;
	m_check = new QPushButton(QStringLiteral("Check worker offline"));
	buttons->addWidget(m_check);
	auto* launchers = new QPushButton(QStringLiteral("Generate MiraBox launchers"));
	buttons->addWidget(launchers);
	auto* enable = new QPushButton(QStringLiteral("Enable startup"));
	auto* disable = new QPushButton(QStringLiteral("Disable startup"));
	buttons->addWidget(enable);
	buttons->addWidget(disable);
	buttons->addStretch(1);
	layout->addLayout(buttons);
	layout->addWidget(
		new QLabel(QStringLiteral("Reproducible worker setup (no automatic model download)"))
	);
	m_setup = new QPlainTextEdit;
	m_setup->setReadOnly(true);
	m_setup->setMaximumHeight(150);
	layout->addWidget(m_setup);
	connect(m_check, &QPushButton::clicked, this, &DiagnosticsDialog::checkWorker);
	connect(launchers, &QPushButton::clicked, this, &DiagnosticsDialog::generateLaunchers);
	connect(enable, &QPushButton::clicked, this, &DiagnosticsDialog::enableStartup);
	connect(disable, &QPushButton::clicked, this, &DiagnosticsDialog::disableStartup);
	m_process = new QProcess(this);
	m_process->setProcessChannelMode(QProcess::MergedChannels);
	connect(
		m_process,
		qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
		this,
		[this](int exitCode, QProcess::ExitStatus)
		{
			m_check->setEnabled(true);
			const QString output = QString::fromUtf8(m_process->readAll()).trimmed();
			m_workerResult->setText(
				exitCode == 0 ? QStringLiteral("Worker dependencies available: ") + output
							  : QStringLiteral("Worker check failed: ") + output
			);
		}
	);
	connect(
		m_process,
		&QProcess::errorOccurred,
		this,
		[this](QProcess::ProcessError)
		{
			m_check->setEnabled(true);
			m_workerResult->setText(
				QStringLiteral("Cannot start worker check: ") + m_process->errorString()
			);
		}
	);
	refresh();
}

QString DiagnosticsDialog::workerScriptPath() const
{
	return deck::WorkerAdapter::resolveScriptPath(
		QCoreApplication::applicationDirPath(), QDir::currentPath()
	);
}

QString DiagnosticsDialog::setupCommand() const
{
	const QString script = workerScriptPath();
	const QString requirements =
		QFileInfo(script).absoluteDir().filePath(QStringLiteral("requirements.txt"));
	const QString python = m_projects->whisper().m_python;
	QString venvDirectory = deck::ProjectStore::defaultWorkerVenvDirectory();
	const QFileInfo pythonInfo(python);
	if (pythonInfo.isAbsolute())
	{
		const QString pythonDirectory = pythonInfo.absolutePath();
		const QString directoryName = QFileInfo(pythonDirectory).fileName();
		if (directoryName.compare(QStringLiteral("Scripts"), Qt::CaseInsensitive) == 0 ||
			directoryName == QStringLiteral("bin"))
		{
			venvDirectory = QFileInfo(pythonDirectory).absolutePath();
		}
	}
#ifdef Q_OS_WIN
	const QString basePython = QStringLiteral("py -3.12");
	const QString venvPython = QDir(venvDirectory).filePath(QStringLiteral("Scripts/python.exe"));
#else
	const QString basePython = QStringLiteral("python3");
	const QString venvPython = QDir(venvDirectory).filePath(QStringLiteral("bin/python"));
#endif
	const auto quoted = [](const QString& path)
	{
		return QStringLiteral("\"") + QDir::toNativeSeparators(path) + QStringLiteral("\"");
	};
	return QStringLiteral("%1 -m venv %2\n"
						  "%3 -m pip install -r %4\n"
						  "# Explicit model download (separate opt-in action):\n"
						  "# %3 %5 --download --model %6\n")
		.arg(
			basePython,
			quoted(venvDirectory),
			quoted(venvPython),
			quoted(requirements),
			quoted(script),
			m_projects->whisper().m_model
		);
}

void DiagnosticsDialog::refresh()
{
	m_config->setText(QStringLiteral("Config: %1\nNative sessions: %2\nLegacy read-only output: %3")
						  .arg(
							  m_projects->configPath(),
							  m_projects->outputDirectory(),
							  m_projects->legacyOutputDirectory().isEmpty()
								  ? QStringLiteral("(none)")
								  : m_projects->legacyOutputDirectory()
						  ));
	const QString script = workerScriptPath();
	m_worker->setText(QStringLiteral("Python: %1\nScript: %2 (%3)\nModel: %4 · device: %5 · "
									 "compute: %6 · threads: %7 · language: %8\n"
									 "Offline environment: HF_HUB_OFFLINE=%9")
						  .arg(
							  m_projects->whisper().m_python,
							  script,
							  QFileInfo::exists(script) ? QStringLiteral("present")
														: QStringLiteral("missing"),
							  m_projects->whisper().m_model,
							  m_projects->whisper().m_device,
							  m_projects->whisper().m_computeType,
							  QString::number(m_projects->whisper().m_cpuThreads),
							  m_projects->whisper().m_language,
							  qEnvironmentVariable("HF_HUB_OFFLINE", QStringLiteral("unset"))
						  ));
	QStringList devices;
	for (const auto& device : deck::AudioRecorder::inputDevices())
	{
		devices.append(
			device.m_description + (device.m_isDefault ? QStringLiteral(" (default)") : QString())
		);
	}
	const QString configured = m_projects->recording().m_audioDeviceId;
	m_devices->setText(
		(devices.isEmpty() ? QStringLiteral("No microphone devices detected")
						   : devices.join(QStringLiteral(", "))) +
		QStringLiteral("\nConfigured device: ") +
		(configured.isEmpty() ? QStringLiteral("system default") : configured)
	);
	const QString platform = QGuiApplication::platformName();
	QString captureText = QStringLiteral("Platform: %1 · Capture backend: ").arg(platform);
#ifdef Q_OS_WIN
	captureText += QStringLiteral(
		"Windows Graphics Capture (automated generated-target matrix recorded; manual OS "
		"consent/indicator, exclusive-game and mixed-DPI checks remain pending)."
	);
#else
	if (platform.startsWith(QStringLiteral("wayland")))
	{
		captureText += QStringLiteral(
			"Wayland portal prototype is restricted by gate G2; no window/portal production "
			"capture is advertised until source identity, freshness, permission and boundary "
			"evidence is recorded."
		);
	}
	else
	{
		captureText += QStringLiteral(
			"Qt display/window capture remains non-qualified; use only where verified and keep "
			"explicit release."
		);
	}
#endif
	m_capture->setText(captureText);
	if (m_startupStatus)
	{
		const QString status = m_startupStatus();
		m_startup->setText(status);
		QStringList problems;
		if (status.contains(QStringLiteral("conflict")) ||
			status.contains(QStringLiteral("More than one")))
		{
			problems.append(QStringLiteral("conflicting mechanisms"));
		}
		if (!problems.isEmpty())
		{
			m_startup->setText(
				status + QStringLiteral("\nWarning: ") + problems.join(QStringLiteral(", "))
			);
		}
	}
	else
	{
		m_startup->setText(QStringLiteral("Startup status unavailable"));
	}
	m_setup->setPlainText(setupCommand());
}

void DiagnosticsDialog::checkWorker()
{
	const QString script = workerScriptPath();
	if (!QFileInfo::exists(script))
	{
		m_workerResult->setText(QStringLiteral("Worker script is missing: ") + script);
		return;
	}
	const QString python = m_projects->whisper().m_python;
	const QFileInfo pythonInfo(python);
	if (pythonInfo.isAbsolute() && !pythonInfo.exists())
	{
		m_workerResult->setText(
			QStringLiteral("Worker Python is missing: ") + QDir::toNativeSeparators(python) +
			QStringLiteral("\nRun the setup commands below.")
		);
		return;
	}
	m_check->setEnabled(false);
	m_workerResult->setText(QStringLiteral("Checking worker offline…"));
	QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
	environment.insert(QStringLiteral("HF_HUB_OFFLINE"), QStringLiteral("1"));
	m_process->setProcessEnvironment(environment);
	m_process->start(
		python,
		{QStringLiteral("-c"),
		 QStringLiteral(
			 "import faster_whisper, av; print('faster-whisper ' + faster_whisper.__version__)"
		 )}
	);
}

void DiagnosticsDialog::generateLaunchers()
{
	const QStringList projects = m_projects->projects().keys();
	if (projects.isEmpty())
	{
		m_launchers->setText(QStringLiteral("Cannot generate launchers: no projects configured"));
		return;
	}
	const QDir applicationDirectory(QCoreApplication::applicationDirPath());
#ifdef Q_OS_WIN
	QString executable =
		applicationDirectory.filePath(QStringLiteral("playtest-deck-launcher.exe"));
	if (!QFileInfo::exists(executable))
	{
		executable = applicationDirectory.filePath(QStringLiteral("playtest-deck-cli.exe"));
	}
#else
	const QString executable = applicationDirectory.filePath(QStringLiteral("playtest-deck-cli"));
#endif
	if (!QFileInfo::exists(executable))
	{
		m_launchers->setText(
			QStringLiteral("Cannot generate launchers: executable not found at ") + executable
		);
		return;
	}
	const QString output = QDir(m_projects->dataDirectory()).filePath(QStringLiteral("mirabox"));
	QString error;
	if (!deck::LauncherGenerator::generate(output, executable, projects, &error))
	{
		m_launchers->setText(QStringLiteral("Launcher generation failed: ") + error);
		return;
	}
	m_launchers->setText(
		QStringLiteral(
			"Generated %1 wrappers in %2 using %3. Regenerate after moving the installation; "
			"assign Run program keys manually."
		)
			.arg(deck::LauncherGenerator::buttonsForProjects(projects).size())
			.arg(output, executable)
	);
}

void DiagnosticsDialog::enableStartup()
{
	if (!m_startupToggle)
	{
		return;
	}
	QString error;
	if (!m_startupToggle(true, &error))
	{
		m_startup->setText(QStringLiteral("Could not enable startup: ") + error);
		return;
	}
	refresh();
}

void DiagnosticsDialog::disableStartup()
{
	if (!m_startupToggle)
	{
		return;
	}
	QString error;
	if (!m_startupToggle(false, &error))
	{
		m_startup->setText(QStringLiteral("Could not disable startup: ") + error);
		return;
	}
	refresh();
}
