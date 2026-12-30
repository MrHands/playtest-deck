#include <QClipboard>
#include <QDir>
#include <QFileDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

#include "../audio/speechsetup.hpp"
#include "speechsettingswidget.hpp"

SpeechSettingsWidget::SpeechSettingsWidget(
	deck::SpeechSetupController* setup, deck::ProjectStore* projects, QWidget* parent
)
	: QWidget(parent), m_setup(setup), m_projects(projects)
{
	setObjectName(QStringLiteral("localTranscriptionPanel"));
	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	auto* title = new QLabel(QStringLiteral("Local transcription"));
	QFont titleFont = title->font();
	titleFont.setBold(true);
	title->setFont(titleFont);
	layout->addWidget(title);
	m_state = new QLabel;
	m_state->setObjectName(QStringLiteral("speechStateLabel"));
	m_state->setWordWrap(true);
	layout->addWidget(m_state);
	m_details = new QLabel;
	m_details->setObjectName(QStringLiteral("speechDetailsLabel"));
	m_details->setWordWrap(true);
	m_details->setTextInteractionFlags(Qt::TextSelectableByMouse);
	layout->addWidget(m_details);
	m_progressLabel = new QLabel;
	m_progressLabel->setObjectName(QStringLiteral("speechProgressLabel"));
	m_progressLabel->setWordWrap(true);
	layout->addWidget(m_progressLabel);
	m_progress = new QProgressBar;
	m_progress->setObjectName(QStringLiteral("speechProgress"));
	m_progress->setRange(0, 100);
	m_progress->setValue(0);
	m_progress->setVisible(false);
	layout->addWidget(m_progress);
	auto* buttons = new QHBoxLayout;
	m_primary = new QPushButton;
	m_primary->setObjectName(QStringLiteral("speechInstallButton"));
	buttons->addWidget(m_primary);
	m_cancel = new QPushButton(QStringLiteral("Cancel"));
	m_cancel->setObjectName(QStringLiteral("speechCancelButton"));
	buttons->addWidget(m_cancel);
	m_import = new QPushButton(QStringLiteral("Import local model…"));
	m_import->setObjectName(QStringLiteral("speechImportButton"));
	buttons->addWidget(m_import);
	m_copy = new QPushButton(QStringLiteral("Copy details"));
	m_copy->setObjectName(QStringLiteral("speechCopyDetails"));
	buttons->addWidget(m_copy);
	m_useInstalled = new QPushButton(QStringLiteral("Use installed runtime"));
	m_useInstalled->setObjectName(QStringLiteral("speechUseInstalledRuntime"));
	buttons->addWidget(m_useInstalled);
	buttons->addStretch(1);
	layout->addLayout(buttons);

	connect(m_primary, &QPushButton::clicked, this, &SpeechSettingsWidget::primaryAction);
	connect(m_cancel, &QPushButton::clicked, m_setup, &deck::SpeechSetupController::cancelInstall);
	connect(m_import, &QPushButton::clicked, this, &SpeechSettingsWidget::importLocalModel);
	connect(
		m_copy,
		&QPushButton::clicked,
		this,
		[this]()
		{
			if (QClipboard* clipboard = QGuiApplication::clipboard())
			{
				clipboard->setText(m_setup->redactedDetails());
			}
		}
	);
	connect(
		m_useInstalled, &QPushButton::clicked, this, &SpeechSettingsWidget::useInstalledRuntime
	);
	connect(
		m_setup, &deck::SpeechSetupController::stateChanged, this, &SpeechSettingsWidget::refresh
	);
	connect(
		m_setup,
		&deck::SpeechSetupController::installProgress,
		this,
		[this](qint64 received, qint64 total)
		{
			if (total > 0)
			{
				m_progress->setRange(0, 100);
				m_progress->setValue(static_cast<int>((received * 100) / total));
			}
			m_progressLabel->setText(QStringLiteral("%1 / %2 MB received")
										 .arg(QString::number(received / (1024.0 * 1024.0), 'f', 1))
										 .arg(QString::number(total / (1024.0 * 1024.0), 'f', 1)));
		}
	);
	refresh();
}

void SpeechSettingsWidget::refresh()
{
	const auto state = m_setup->state();
	m_state->setText(m_setup->summary());
	m_details->setText(m_setup->redactedDetails());
	const bool installing = state == deck::SpeechSetupController::State::Installing;
	const bool verifying = state == deck::SpeechSetupController::State::Verifying;
	const bool runtimeValid = m_setup->runtime().isValid();
	const auto modelState = m_setup->modelStatus().m_state;
	const bool modelPresent = modelState == deck::SpeechModelStatus::State::Present;
	const bool modelDamaged = modelState == deck::SpeechModelStatus::State::Invalid ||
		modelState == deck::SpeechModelStatus::State::Incomplete;
	m_progress->setVisible(installing || verifying);
	m_progress->setRange(0, verifying ? 0 : 100);
	if (installing)
	{
		m_progressLabel->setText(QStringLiteral("Preparing download…"));
	}
	else if (verifying)
	{
		m_progressLabel->setText(QStringLiteral("Loading model and decoding speech fixture…"));
	}
	else
	{
		m_progressLabel->clear();
	}
	m_cancel->setVisible(installing);
	m_import->setVisible(
		!installing && !verifying && runtimeValid &&
		(state == deck::SpeechSetupController::State::RuntimeReadyModelAbsent ||
		 state == deck::SpeechSetupController::State::Failed ||
		 state == deck::SpeechSetupController::State::ModelPresent)
	);
	m_copy->setVisible(!installing && !verifying);
	m_useInstalled->setVisible(
		!installing && !verifying && !m_projects->whisper().m_python.isEmpty() &&
		(state == deck::SpeechSetupController::State::WorkerMissing ||
		 state == deck::SpeechSetupController::State::Failed)
	);
	m_primary->setEnabled(!installing && !verifying);
	switch (state)
	{
	case deck::SpeechSetupController::State::WorkerMissing:
		m_primary->setVisible(true);
		m_primary->setText(QStringLiteral("Repair installation / choose compatible worker…"));
		break;
	case deck::SpeechSetupController::State::RuntimeReadyModelAbsent:
		m_primary->setVisible(true);
		m_primary->setText(QStringLiteral("Install local transcription"));
		break;
	case deck::SpeechSetupController::State::Installing:
		m_primary->setVisible(false);
		break;
	case deck::SpeechSetupController::State::ModelPresent:
		m_primary->setVisible(true);
		m_primary->setText(QStringLiteral("Verify offline"));
		break;
	case deck::SpeechSetupController::State::Verifying:
		m_primary->setVisible(false);
		break;
	case deck::SpeechSetupController::State::Ready:
		m_primary->setVisible(true);
		m_primary->setText(QStringLiteral("Test dictation"));
		break;
	case deck::SpeechSetupController::State::Failed:
		m_primary->setVisible(true);
		m_primary->setText(
			modelPresent	   ? QStringLiteral("Retry verification")
				: modelDamaged ? QStringLiteral("Restore installation")
							   : QStringLiteral("Retry install")
		);
		break;
	}
}

void SpeechSettingsWidget::primaryAction()
{
	switch (m_setup->state())
	{
	case deck::SpeechSetupController::State::WorkerMissing:
	{
		QMessageBox choice(this);
		choice.setWindowTitle(QStringLiteral("Worker missing or incompatible"));
		choice.setText(m_setup->runtime().describe());
		auto* choose =
			choice.addButton(QStringLiteral("Choose compatible worker…"), QMessageBox::AcceptRole);
		auto* useInstalled =
			choice.addButton(QStringLiteral("Use installed runtime"), QMessageBox::ActionRole);
		choice.addButton(QMessageBox::Cancel);
		if (!m_setup->runtime().isValid() && !m_projects->whisper().m_python.isEmpty())
		{
			useInstalled->setEnabled(true);
		}
		else
		{
			useInstalled->setEnabled(false);
		}
		choice.exec();
		if (choice.clickedButton() == choose)
		{
			chooseCustomWorker();
		}
		else if (choice.clickedButton() == useInstalled)
		{
			useInstalledRuntime();
		}
		break;
	}
	case deck::SpeechSetupController::State::RuntimeReadyModelAbsent:
	case deck::SpeechSetupController::State::Failed:
	{
		const auto modelState = m_setup->modelStatus().m_state;
		const bool modelPresent = modelState == deck::SpeechModelStatus::State::Present;
		const bool modelDamaged = modelState == deck::SpeechModelStatus::State::Invalid ||
			modelState == deck::SpeechModelStatus::State::Incomplete;
		if (modelPresent)
		{
			m_setup->verifyOffline();
		}
		else
		{
			confirmInstall(m_setup, this, modelDamaged);
		}
		break;
	}
	case deck::SpeechSetupController::State::ModelPresent:
	case deck::SpeechSetupController::State::Ready:
		m_setup->verifyOffline();
		break;
	case deck::SpeechSetupController::State::Installing:
	case deck::SpeechSetupController::State::Verifying:
		break;
	}
}

void SpeechSettingsWidget::installWithConsent()
{
	confirmInstall(m_setup, this, false);
}

bool SpeechSettingsWidget::confirmInstall(
	deck::SpeechSetupController* setup, QWidget* parent, bool restore
)
{
	if (!setup)
	{
		return false;
	}
	const auto entry = setup->selectedModel();
	if (!entry)
	{
		return false;
	}
	const QString location = QDir(setup->modelCacheRoot())
								 .filePath(entry->m_id + QStringLiteral("-") + entry->m_revision);
	QMessageBox consent(parent);
	consent.setWindowTitle(
		restore ? QStringLiteral("Restore local transcription")
				: QStringLiteral("Install local transcription")
	);
	consent.setIcon(QMessageBox::Question);
	consent.setText(
		restore ? QStringLiteral("Restore %1?").arg(entry->m_displayName)
				: QStringLiteral("Install %1?").arg(entry->m_displayName)
	);
	consent.setInformativeText(
		QStringLiteral(
			"%1\nModel: %2\nEstimated download: %3 MB\nEstimated storage: %4 MB\n"
			"Location: %5\n\nDownload only starts after you confirm. The damaged or incomplete "
			"files are replaced only after the new files are verified; the previous working "
			"model is kept if installation fails or is cancelled."
		)
			.arg(
				restore
					? QStringLiteral("Damaged or incomplete model files will be replaced and then "
									 "verified offline.")
					: QStringLiteral(
						  "Local transcription will be installed and can be verified offline."
					  ),
				entry->m_id,
				QString::number(entry->m_downloadBytes / (1024.0 * 1024.0), 'f', 1),
				QString::number(entry->m_storageBytes / (1024.0 * 1024.0), 'f', 1),
				QDir::toNativeSeparators(location)
			)
	);
	consent.setStandardButtons(QMessageBox::Cancel | QMessageBox::Yes);
	consent.setDefaultButton(QMessageBox::Cancel);
	if (consent.exec() != QMessageBox::Yes)
	{
		return false;
	}
	return restore ? setup->restoreModelInstallation() : setup->startInstall();
}

void SpeechSettingsWidget::chooseCustomWorker()
{
	const QString file = QFileDialog::getOpenFileName(
		this,
		QStringLiteral("Choose compatible worker"),
		QDir::homePath(),
		QStringLiteral("Python executable (*.exe python python3);;All files (*)")
	);
	if (file.isEmpty())
	{
		return;
	}
	deck::WhisperConfig whisper = m_projects->whisper();
	whisper.m_python = QDir::toNativeSeparators(file);
	QString error;
	if (!m_projects->updateWhisper(whisper, &error))
	{
		QMessageBox::warning(this, QStringLiteral("Local transcription"), error);
		return;
	}
	m_setup->refresh();
}

void SpeechSettingsWidget::useInstalledRuntime()
{
	deck::WhisperConfig whisper = m_projects->whisper();
	whisper.m_python.clear();
	QString error;
	if (!m_projects->updateWhisper(whisper, &error))
	{
		QMessageBox::warning(this, QStringLiteral("Local transcription"), error);
		return;
	}
	m_setup->refresh();
}

void SpeechSettingsWidget::importLocalModel()
{
	const QString folder = QFileDialog::getExistingDirectory(
		this, QStringLiteral("Import local model folder"), QDir::homePath()
	);
	if (folder.isEmpty())
	{
		return;
	}
	if (!m_setup->importLocalModel(folder))
	{
		QMessageBox::warning(this, QStringLiteral("Local transcription"), m_setup->lastError());
	}
}
