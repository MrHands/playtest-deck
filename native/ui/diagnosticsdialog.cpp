#include <QClipboard>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFormLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

#include "../audio/audiorecorder.hpp"
#include "../audio/workeradapter.hpp"
#include "diagnosticsdialog.hpp"
#include "launchergenerator.hpp"
#include "speechsettingswidget.hpp"

DiagnosticsDialog::DiagnosticsDialog(
	deck::ProjectStore* projects,
	deck::SpeechSetupController* speechSetup,
	std::function<QString()> startupStatus,
	std::function<bool(bool, QString*)> startupToggle,
	QWidget* parent,
	std::function<QJsonArray()> activityProvider
)
	: QDialog(parent), m_projects(projects), m_speechSetup(speechSetup),
	  m_startupStatus(std::move(startupStatus)), m_startupToggle(std::move(startupToggle)),
	  m_activityProvider(std::move(activityProvider))
{
	setWindowTitle(QStringLiteral("Playtest Deck diagnostics"));
	resize(780, 620);
	setMinimumSize(560, 420);
	auto* outer = new QVBoxLayout(this);
	auto* scroll = new QScrollArea;
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	auto* content = new QWidget;
	auto* layout = new QVBoxLayout(content);
	auto* form = new QFormLayout;
	m_config = new QLabel;
	m_config->setWordWrap(true);
	m_projectActivity = new QLabel;
	m_projectActivity->setObjectName(QStringLiteral("diagnosticsProjectActivity"));
	m_projectActivity->setWordWrap(true);
	m_projectActivity->setTextInteractionFlags(Qt::TextSelectableByMouse);
	m_worker = new QLabel;
	m_worker->setWordWrap(true);
	m_workerResult = new QLabel(QStringLiteral("Offline verification not run"));
	m_workerResult->setObjectName(QStringLiteral("diagnosticsWorkerResult"));
	m_workerResult->setWordWrap(true);
	m_devices = new QLabel;
	m_devices->setWordWrap(true);
	m_capture = new QLabel;
	m_capture->setWordWrap(true);
	m_launchers = new QLabel(QStringLiteral("MiraBox launchers not generated"));
	m_launchers->setWordWrap(true);
	m_startup = new QLabel;
	m_startup->setWordWrap(true);
	form->addRow(QStringLiteral("Configuration"), m_config);
	form->addRow(QStringLiteral("Local transcription"), m_worker);
	form->addRow(QStringLiteral("Offline verification"), m_workerResult);
	form->addRow(QStringLiteral("Microphones"), m_devices);
	form->addRow(QStringLiteral("Capture"), m_capture);
	form->addRow(QStringLiteral("MiraBox launchers"), m_launchers);
	form->addRow(QStringLiteral("Startup"), m_startup);
	form->addRow(QStringLiteral("Project activity"), m_projectActivity);
	layout->addLayout(form);
	auto* buttons = new QHBoxLayout;
	m_check = new QPushButton(QStringLiteral("Verify offline"));
	m_check->setObjectName(QStringLiteral("diagnosticsVerifyOffline"));
	m_check->setEnabled(m_speechSetup != nullptr);
	buttons->addWidget(m_check);
	m_restore = new QPushButton(QStringLiteral("Restore installation…"));
	m_restore->setObjectName(QStringLiteral("diagnosticsRestoreModel"));
	m_restore->setVisible(false);
	buttons->addWidget(m_restore);
	auto* launchers = new QPushButton(QStringLiteral("Generate MiraBox launchers"));
	launchers->setObjectName(QStringLiteral("diagnosticsGenerateLaunchers"));
	buttons->addWidget(launchers);
	auto* enable = new QPushButton(QStringLiteral("Enable startup"));
	buttons->addWidget(enable);
	auto* disable = new QPushButton(QStringLiteral("Disable startup"));
	buttons->addWidget(disable);
	buttons->addStretch(1);
	layout->addLayout(buttons);
	auto* detailsRow = new QHBoxLayout;
	m_detailsToggle = new QToolButton;
	m_detailsToggle->setObjectName(QStringLiteral("diagnosticsDetailsToggle"));
	m_detailsToggle->setText(QStringLiteral("Show technical details"));
	m_detailsToggle->setCheckable(true);
	m_detailsToggle->setChecked(false);
	m_detailsToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
	m_detailsToggle->setArrowType(Qt::RightArrow);
	detailsRow->addWidget(m_detailsToggle);
	detailsRow->addStretch(1);
	m_copy = new QPushButton(QStringLiteral("Copy details"));
	m_copy->setObjectName(QStringLiteral("diagnosticsCopyDetails"));
	detailsRow->addWidget(m_copy);
	layout->addLayout(detailsRow);
	m_details = new QPlainTextEdit;
	m_details->setObjectName(QStringLiteral("diagnosticsTechnicalDetails"));
	m_details->setReadOnly(true);
	m_details->setVisible(false);
	m_details->setMinimumHeight(160);
	layout->addWidget(m_details);
	layout->addStretch(1);
	scroll->setWidget(content);
	outer->addWidget(scroll, 1);
	auto* closeRow = new QHBoxLayout;
	closeRow->addStretch(1);
	auto* close = new QPushButton(QStringLiteral("Close"));
	closeRow->addWidget(close);
	outer->addLayout(closeRow);

	connect(m_check, &QPushButton::clicked, this, &DiagnosticsDialog::checkWorker);
	connect(m_restore, &QPushButton::clicked, this, &DiagnosticsDialog::restoreModel);
	connect(launchers, &QPushButton::clicked, this, &DiagnosticsDialog::generateLaunchers);
	connect(enable, &QPushButton::clicked, this, &DiagnosticsDialog::enableStartup);
	connect(disable, &QPushButton::clicked, this, &DiagnosticsDialog::disableStartup);
	connect(close, &QPushButton::clicked, this, &QDialog::accept);
	connect(m_copy, &QPushButton::clicked, this, &DiagnosticsDialog::copyDetails);
	connect(
		m_detailsToggle,
		&QToolButton::toggled,
		this,
		[this](bool shown)
		{
			m_details->setVisible(shown);
			m_detailsToggle->setArrowType(shown ? Qt::DownArrow : Qt::RightArrow);
			m_detailsToggle->setText(
				shown ? QStringLiteral("Hide technical details")
					  : QStringLiteral("Show technical details")
			);
		}
	);
	if (m_speechSetup)
	{
		connect(
			m_speechSetup,
			&deck::SpeechSetupController::stateChanged,
			this,
			&DiagnosticsDialog::refresh
		);
		connect(
			m_speechSetup,
			&deck::SpeechSetupController::probeFinished,
			this,
			[this](bool ok, const QString& error, const QString& details)
			{
				m_workerResult->setText(
					ok ? QStringLiteral("Offline verification passed: model loaded and speech "
										"fixture decoded")
					   : QStringLiteral("Offline verification failed: ") + error +
							(details.isEmpty()
								 ? QString()
								 : QStringLiteral(" (") + details + QStringLiteral(")"))
				);
				refresh();
			}
		);
	}
	refresh();
}

void DiagnosticsDialog::refresh()
{
	const QString outputName = QFileInfo(m_projects->outputDirectory()).fileName();
	m_config->setText(
		QStringLiteral("Configuration loaded · native output folder: %1 · legacy read-only: %2")
			.arg(
				outputName.isEmpty() ? QStringLiteral("(default)") : outputName,
				m_projects->legacyOutputDirectory().isEmpty() ? QStringLiteral("none")
															  : QStringLiteral("present")
			)
	);
	if (m_speechSetup)
	{
		const deck::SpeechRuntime runtime = m_speechSetup->runtime();
		m_worker->setText(
			QStringLiteral("State: %1\n%2\nModel: %3 · device: %4 · compute: %5 · language: %6")
				.arg(
					m_speechSetup->stateName(),
					m_speechSetup->redactedDetails(),
					m_projects->whisper().m_model,
					m_projects->whisper().m_device,
					m_projects->whisper().m_computeType,
					m_projects->whisper().m_language
				)
		);
		m_check->setEnabled(
			!m_speechSetup->isVerifying() && !m_speechSetup->isInstalling() && runtime.isValid()
		);
		const auto modelState = m_speechSetup->modelStatus().m_state;
		const bool modelDamaged = modelState == deck::SpeechModelStatus::State::Invalid ||
			modelState == deck::SpeechModelStatus::State::Incomplete;
		m_restore->setVisible(modelDamaged);
		m_restore->setEnabled(
			!m_speechSetup->isVerifying() && !m_speechSetup->isInstalling() && runtime.isValid()
		);
	}
	else
	{
		m_worker->setText(QStringLiteral("Local transcription setup controller is unavailable"));
		m_check->setEnabled(false);
		m_restore->setVisible(false);
	}
	QStringList devices;
	QString configuredDescription;
	const QString configured = m_projects->recording().m_audioDeviceId;
	for (const auto& device : deck::AudioRecorder::inputDevices())
	{
		devices.append(
			device.m_description + (device.m_isDefault ? QStringLiteral(" (default)") : QString())
		);
		if (!configured.isEmpty() && device.m_id == configured)
		{
			configuredDescription = device.m_description;
		}
	}
	const QString configuredText = configured.isEmpty() ? QStringLiteral("system default")
		: !configuredDescription.isEmpty()
		? configuredDescription
		: QStringLiteral("configured device (not currently connected)");
	m_devices->setText(
		(devices.isEmpty() ? QStringLiteral("No microphone devices detected")
						   : devices.join(QStringLiteral(", "))) +
		QStringLiteral("\nConfigured device: ") + configuredText
	);
	const QString platform = QGuiApplication::platformName();
#ifdef Q_OS_WIN
	const QString backend = QStringLiteral("Windows Graphics Capture");
#else
	const QString backend = platform.startsWith(QStringLiteral("wayland"))
		? QStringLiteral("Wayland production capture disabled by G2")
		: QStringLiteral("legacy display capture (limited)");
#endif
	m_capture->setText(
		QStringLiteral(
			"Platform: %1 · backend: %2\nSupport matrix and accepted gaps: "
			"docs/capture-matrix.md and KNOWN-ISSUES.md. Unverified checks are not passed."
		)
			.arg(platform, backend)
	);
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
	m_projectActivity->setText(projectActivityText());
	updateTechnicalDetails();
}

QString DiagnosticsDialog::projectActivityText() const
{
	if (!m_activityProvider)
	{
		return QStringLiteral("Project activity is unavailable");
	}
	const QJsonArray records = m_activityProvider();
	if (records.isEmpty())
	{
		return QStringLiteral("No unfinished project activity");
	}
	QStringList lines;
	for (const QJsonValue& value : records)
	{
		const QJsonObject record = value.toObject();
		const QString job = record.value(QStringLiteral("jobId")).toString();
		QString line = record.value(QStringLiteral("project")).toString() +
			QStringLiteral(" · session ") + record.value(QStringLiteral("sessionId")).toString() +
			QStringLiteral(" · ") + record.value(QStringLiteral("kind")).toString();
		if (!job.isEmpty())
		{
			line += QLatin1Char(' ') + job;
		}
		line += QStringLiteral(" · ") + record.value(QStringLiteral("status")).toString() +
			QStringLiteral(" · ") + record.value(QStringLiteral("state")).toString();
		lines.append(line);
	}
	return lines.join(QLatin1Char('\n'));
}

QString DiagnosticsDialog::technicalDetails() const
{
	QStringList lines;
	lines.append(QStringLiteral("Configuration:") + QLatin1Char('\n') + m_projects->configPath());
	lines.append(QStringLiteral("Native sessions: ") + m_projects->outputDirectory());
	lines.append(
		QStringLiteral("Legacy output (read-only): ") +
		(m_projects->legacyOutputDirectory().isEmpty() ? QStringLiteral("(none)")
													   : m_projects->legacyOutputDirectory())
	);
	if (m_speechSetup)
	{
		const deck::SpeechRuntime runtime = m_speechSetup->runtime();
		lines.append(
			QStringLiteral("Worker runtime state: ") + runtime.stateName() + QLatin1Char('\n') +
			runtime.describe()
		);
		lines.append(QStringLiteral("Worker runtime discovery: ") + runtime.discoveryName());
		lines.append(
			QStringLiteral("Missing runtime components: ") +
			(runtime.m_missingComponents.isEmpty()
				 ? QStringLiteral("(none)")
				 : runtime.m_missingComponents.join(QStringLiteral(", ")))
		);
		if (!runtime.m_recoveryCommand.isEmpty())
		{
			lines.append(QStringLiteral("Recovery command: ") + runtime.m_recoveryCommand);
		}
		const QString modelInvocationPath = !m_speechSetup->resolvedModelPath().isEmpty()
			? m_speechSetup->resolvedModelPath()
			: !m_speechSetup->modelStatus().m_directory.isEmpty()
			? m_speechSetup->modelStatus().m_directory + QStringLiteral(" (damaged or incomplete)")
			: QStringLiteral("(model not installed)");
		lines.append(
			QStringLiteral("Probe invocation: --mode probe --model %1 --device %2 --compute-type "
						   "%3 --cpu-threads %4 --language %5")
				.arg(
					modelInvocationPath,
					m_projects->whisper().m_device,
					m_projects->whisper().m_computeType,
					QString::number(m_projects->whisper().m_cpuThreads),
					m_projects->whisper().m_language
				)
		);
		lines.append(
			QStringLiteral("Redacted details:") + QLatin1Char('\n') +
			m_speechSetup->redactedDetails()
		);
	}
	else
	{
		lines.append(QStringLiteral("Local transcription setup controller unavailable"));
	}
	lines.append(QStringLiteral("Project activity:") + QLatin1Char('\n') + projectActivityText());
	QString text = lines.join(QStringLiteral("\n\n"));
	auto replacePath = [&text](const QString& path, const QString& placeholder)
	{
		if (path.isEmpty())
		{
			return;
		}
		text.replace(
			QDir::toNativeSeparators(QDir::cleanPath(path)), placeholder, Qt::CaseInsensitive
		);
		text.replace(QDir::cleanPath(path), placeholder, Qt::CaseInsensitive);
	};
	replacePath(QDir::homePath(), QStringLiteral("%USERPROFILE%"));
	replacePath(QCoreApplication::applicationDirPath(), QStringLiteral("<install>"));
	replacePath(QDir::tempPath(), QStringLiteral("<temp>"));
	return text;
}

void DiagnosticsDialog::updateTechnicalDetails()
{
	m_details->setPlainText(technicalDetails());
}

void DiagnosticsDialog::copyDetails()
{
	if (QClipboard* clipboard = QGuiApplication::clipboard())
	{
		clipboard->setText(technicalDetails());
	}
}

void DiagnosticsDialog::checkWorker()
{
	if (!m_speechSetup)
	{
		m_workerResult->setText(QStringLiteral("Local transcription setup controller is unavailable"
		));
		return;
	}
	m_workerResult->setText(QStringLiteral("Verifying model and bundled speech fixture offline…"));
	if (!m_speechSetup->verifyOffline())
	{
		if (m_speechSetup->state() == deck::SpeechSetupController::State::WorkerMissing)
		{
			m_workerResult->setText(
				QStringLiteral("Worker missing or incompatible: ") + m_speechSetup->details()
			);
		}
		else if (m_speechSetup->modelStatus().m_state == deck::SpeechModelStatus::State::Missing)
		{
			m_workerResult->setText(
				QStringLiteral("Model is not installed. Install local transcription from Settings.")
			);
		}
		else if (m_speechSetup->modelStatus().m_state == deck::SpeechModelStatus::State::Invalid ||
				 m_speechSetup->modelStatus().m_state == deck::SpeechModelStatus::State::Incomplete)
		{
			m_workerResult->setText(
				QStringLiteral(
					"Model files are damaged or incomplete: %1\nUse Restore installation to "
					"replace and verify the model."
				)
					.arg(m_speechSetup->modelStatus().m_error)
			);
		}
		else
		{
			m_workerResult->setText(
				QStringLiteral("Offline verification could not start: ") + m_speechSetup->details()
			);
		}
		refresh();
	}
}

void DiagnosticsDialog::restoreModel()
{
	if (!m_speechSetup)
	{
		return;
	}
	if (SpeechSettingsWidget::confirmInstall(m_speechSetup, this, true))
	{
		m_workerResult->setText(
			QStringLiteral("Restoring the local transcription model installation…")
		);
	}
	refresh();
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
