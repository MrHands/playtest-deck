#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSettings>
#include <QSignalBlocker>
#include <QTextBrowser>
#include <QTimer>
#include <QUuid>
#include <QVBoxLayout>
#include <algorithm>

#include "../audio/audiorecorder.hpp"
#include "../audio/speechsetup.hpp"
#include "../storage/reportexporter.hpp"
#include "mainwindow.hpp"
#include "projecteditordialog.hpp"
#include "projectmanagerdialog.hpp"
#include "reviewwindow.hpp"
#include "speechsettingswidget.hpp"

namespace
{
	struct ProjectDialogGuard
	{
		explicit ProjectDialogGuard(deck::SessionController* controller) : m_controller(controller)
		{
			m_controller->setProjectDialogOpen(true);
		}
		~ProjectDialogGuard()
		{
			m_controller->setProjectDialogOpen(false);
		}
		deck::SessionController* m_controller;
	};

	QIcon makeButtonIcon(const QString& color, const QString& glyph)
	{
		QPixmap pixmap(48, 48);
		pixmap.fill(Qt::transparent);
		QPainter painter(&pixmap);
		painter.setRenderHint(QPainter::Antialiasing);
		painter.setPen(Qt::NoPen);
		painter.setBrush(QColor(QStringLiteral("#20222e")));
		painter.drawRoundedRect(QRectF(1, 1, 46, 46), 10, 10);
		painter.setPen(QColor(color));
		QFont font = painter.font();
		font.setPointSize(22);
		font.setBold(true);
		painter.setFont(font);
		painter.drawText(pixmap.rect(), Qt::AlignCenter, glyph);
		return QIcon(pixmap);
	}

	QPushButton* makeDeckButton(const QString& text, const QString& color, const QString& glyph)
	{
		auto* button = new QPushButton(text);
		button->setIcon(makeButtonIcon(color, glyph));
		button->setIconSize(QSize(40, 40));
		button->setMinimumHeight(72);
		button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
		QFont font = button->font();
		font.setPointSize(11);
		font.setBold(true);
		button->setFont(font);
		button->setStyleSheet(
			QStringLiteral(
				"QPushButton { background: %1; color: #111520; border: none; border-radius: 12px; "
				"padding: 8px 12px; text-align: left; }"
				"QPushButton:disabled { background: #3a3d4d; color: #8d90a0; }"
				"QPushButton:checked { border: 3px solid #ffffff; }"
			)
				.arg(color)
		);
		return button;
	}

	QString statusText(const QJsonObject& status)
	{
		const QJsonObject recording = status.value(QStringLiteral("recording")).toObject();
		const QJsonValue activeValue = status.value(QStringLiteral("active"));
		const QJsonValue latestValue = status.value(QStringLiteral("latest"));
		if (!recording.isEmpty())
		{
			return QStringLiteral("● %1 #%2")
				.arg(recording.value(QStringLiteral("state")).toString().toUpper())
				.arg(recording.value(QStringLiteral("id")).toString());
		}
		if (activeValue.isObject())
		{
			const QJsonObject active = activeValue.toObject();
			return QStringLiteral("Live · %1").arg(active.value(QStringLiteral("id")).toString());
		}
		if (latestValue.isObject())
		{
			const QJsonObject latest = latestValue.toObject();
			return QStringLiteral("Session %1 · %2")
				.arg(latest.value(QStringLiteral("status")).toString())
				.arg(latest.value(QStringLiteral("id")).toString());
		}
		return QStringLiteral("Ready to start");
	}

	QString entryText(const QJsonObject& entry)
	{
		QStringList images;
		for (const auto& image : entry.value(QStringLiteral("images")).toArray())
		{
			const QJsonObject shot = image.toObject();
			const QString error = shot.value(QStringLiteral("error")).toString();
			images.append(
				shot.value(QStringLiteral("kind")).toString() + QLatin1Char(' ') +
				(error.isEmpty() ? shot.value(QStringLiteral("status")).toString() : error)
			);
		}
		QString detail = entry.value(QStringLiteral("error")).toString();
		if (detail.isEmpty())
		{
			detail = entry.value(QStringLiteral("transcript")).toString();
		}
		if (detail.isEmpty())
		{
			const QString status = entry.value(QStringLiteral("status")).toString();
			detail = status == QStringLiteral("none") ? QString() : status;
		}
		QString line = QStringLiteral("#%1  %2  ·  %3")
						   .arg(entry.value(QStringLiteral("id")).toString())
						   .arg(entry.value(QStringLiteral("kind")).toString())
						   .arg(entry.value(QStringLiteral("time")).toString());
		if (!detail.isEmpty())
		{
			line += QLatin1Char('\n') + detail;
		}
		if (!images.isEmpty())
		{
			line += QStringLiteral("  ·  ") + images.join(QStringLiteral(", "));
		}
		return line;
	}
} // namespace

MainWindow::MainWindow(
	deck::ProjectStore* projects, deck::SessionController* controller, QWidget* parent
)
	: QWidget(parent), m_projects(projects), m_controller(controller)
{
	setWindowTitle(QStringLiteral("Playtest Deck"));
	resize(1080, 780);
	auto* layout = new QVBoxLayout(this);

	auto* header = new QHBoxLayout;
	auto* title = new QLabel(QStringLiteral("▦ Playtest Deck"));
	QFont titleFont = title->font();
	titleFont.setPointSize(18);
	titleFont.setBold(true);
	title->setFont(titleFont);
	header->addWidget(title);
	header->addStretch(1);
	m_stateLabel = new QLabel;
	m_stateLabel->setObjectName(QStringLiteral("state"));
	m_stateLabel->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 13pt;"));
	header->addWidget(m_stateLabel);
	layout->addLayout(header);

	auto* projectRow = new QGridLayout;
	projectRow->addWidget(new QLabel(QStringLiteral("Project:")), 0, 0);
	m_projectCombo = new QComboBox;
	m_projectCombo->setMinimumWidth(180);
	m_projectCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	m_projectCombo->setObjectName(QStringLiteral("projectSelector"));
	projectRow->addWidget(m_projectCombo, 0, 1);
	m_editProjectButton = new QPushButton(QStringLiteral("Edit project…"));
	m_editProjectButton->setObjectName(QStringLiteral("editProject"));
	projectRow->addWidget(m_editProjectButton, 0, 2);
	m_manageProjectsButton = new QPushButton(QStringLiteral("Manage projects…"));
	m_manageProjectsButton->setObjectName(QStringLiteral("manageProjects"));
	projectRow->addWidget(m_manageProjectsButton, 0, 3);
	m_elapsedLabel = new QLabel(QStringLiteral("00:00:00"));
	m_elapsedLabel->setStyleSheet(QStringLiteral("color: #8d90a0;"));
	m_sharingLabel = new QLabel(QStringLiteral("Capture sharing: OFF"));
	m_sharingLabel->setStyleSheet(QStringLiteral("color: #8d90a0;"));
	m_pendingLabel = new QLabel(QStringLiteral("Notes processing: 0"));
	projectRow->addWidget(m_elapsedLabel, 1, 0);
	projectRow->addWidget(m_sharingLabel, 1, 1, Qt::AlignLeft);
	projectRow->addWidget(m_pendingLabel, 1, 2, 1, 2, Qt::AlignRight);
	projectRow->setColumnStretch(1, 1);
	layout->addLayout(projectRow);

	m_emptyState = new QWidget;
	m_emptyState->setObjectName(QStringLiteral("emptyProjectsState"));
	auto* emptyRow = new QHBoxLayout(m_emptyState);
	emptyRow->setContentsMargins(0, 0, 0, 0);
	emptyRow->addWidget(new QLabel(QStringLiteral("No projects configured yet.")));
	m_createFirstProjectButton = new QPushButton(QStringLiteral("Create your first project"));
	m_createFirstProjectButton->setObjectName(QStringLiteral("createFirstProject"));
	emptyRow->addWidget(m_createFirstProjectButton);
	m_importConfigButton = new QPushButton(QStringLiteral("Import existing configuration…"));
	m_importConfigButton->setObjectName(QStringLiteral("importExistingConfig"));
	emptyRow->addWidget(m_importConfigButton);
	emptyRow->addStretch(1);
	layout->addWidget(m_emptyState);

	auto* keysLayout = new QGridLayout;
	keysLayout->setSpacing(10);
	m_startButton = makeDeckButton(
		QStringLiteral("Start session"), QStringLiteral("#baff68"), QStringLiteral("▶")
	);
	m_startButton->setObjectName(QStringLiteral("startSession"));
	m_noteButton = makeDeckButton(
		QStringLiteral("Record note"), QStringLiteral("#ff839a"), QStringLiteral("●")
	);
	m_screenshotButton = makeDeckButton(
		QStringLiteral("Screenshot"), QStringLiteral("#69d9ff"), QStringLiteral("▣")
	);
	m_endButton = makeDeckButton(
		QStringLiteral("End session"), QStringLiteral("#ffc174"), QStringLiteral("■")
	);
	m_bugButton = makeDeckButton(
		QStringLiteral("Report bug"), QStringLiteral("#ffa16f"), QStringLiteral("⚑")
	);
	m_positiveButton = makeDeckButton(
		QStringLiteral("Record win"), QStringLiteral("#ff94d8"), QStringLiteral("♥")
	);
	m_bookmarkButton =
		makeDeckButton(QStringLiteral("Bookmark"), QStringLiteral("#c1a0ff"), QStringLiteral("★"));
	m_reportButton = makeDeckButton(
		QStringLiteral("View report"), QStringLiteral("#97acff"), QStringLiteral("▤")
	);
	m_drawButton = makeDeckButton(
		QStringLiteral("Draw & save"), QStringLiteral("#8affd1"), QStringLiteral("✎")
	);
	keysLayout->addWidget(m_startButton, 0, 0);
	keysLayout->addWidget(m_noteButton, 0, 1);
	keysLayout->addWidget(m_screenshotButton, 0, 2);
	keysLayout->addWidget(m_endButton, 0, 3);
	keysLayout->addWidget(m_bugButton, 1, 0);
	keysLayout->addWidget(m_positiveButton, 1, 1);
	keysLayout->addWidget(m_bookmarkButton, 1, 2);
	keysLayout->addWidget(m_reportButton, 1, 3);
	keysLayout->addWidget(m_drawButton, 2, 0);
	m_captureAreaButton = makeDeckButton(
		QStringLiteral("Set capture area…"), QStringLiteral("#ffd166"), QStringLiteral("◫")
	);
	m_captureAreaButton->setObjectName(QStringLiteral("captureAreaButton"));
	keysLayout->addWidget(m_captureAreaButton, 2, 1);
	auto* areaSummary = new QWidget;
	areaSummary->setObjectName(QStringLiteral("captureAreaSummaryWidget"));
	auto* areaLayout = new QHBoxLayout(areaSummary);
	areaLayout->setContentsMargins(0, 0, 0, 0);
	m_captureAreaLabel = new QLabel;
	m_captureAreaLabel->setObjectName(QStringLiteral("captureAreaSummary"));
	m_captureAreaLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	m_captureAreaLabel->setMinimumWidth(0);
	m_captureAreaLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
	areaLayout->addWidget(m_captureAreaLabel, 1);
	m_clearAreaButton = new QPushButton(QStringLiteral("Clear area"));
	m_clearAreaButton->setObjectName(QStringLiteral("clearCaptureArea"));
	areaLayout->addWidget(m_clearAreaButton);
	keysLayout->addWidget(areaSummary, 2, 2, 1, 2);
	layout->addLayout(keysLayout);

	auto* tools = new QHBoxLayout;
	m_hideButton = new QPushButton(QStringLiteral("Hide to tray"));
	m_settingsButton = new QPushButton(QStringLiteral("Settings"));
	auto* review = new QPushButton(QStringLiteral("Review sessions"));
	review->setObjectName(QStringLiteral("reviewSessions"));
	auto* diagnostics = new QPushButton(QStringLiteral("Diagnostics"));
	auto* quit = new QPushButton(QStringLiteral("Quit"));
	tools->addWidget(m_hideButton);
	tools->addWidget(m_settingsButton);
	tools->addWidget(review);
	tools->addWidget(diagnostics);
	tools->addStretch(1);
	tools->addWidget(quit);
	connect(
		diagnostics,
		&QPushButton::clicked,
		this,
		[this]()
		{
			emit diagnosticsRequested();
		}
	);
	connect(
		review,
		&QPushButton::clicked,
		this,
		[this]()
		{
			auto* window = new ReviewWindow(m_projects, m_controller);
			window->setAttribute(Qt::WA_DeleteOnClose);
			window->show();
		}
	);
	layout->addLayout(tools);

	m_noticeBanner = new QFrame;
	m_noticeBanner->setObjectName(QStringLiteral("noticeBanner"));
	m_noticeBanner->setVisible(false);
	auto* noticeLayout = new QVBoxLayout(m_noticeBanner);
	noticeLayout->setContentsMargins(10, 6, 10, 6);
	noticeLayout->setSpacing(4);
	auto* noticeRow = new QHBoxLayout;
	m_noticeIcon = new QLabel;
	m_noticeIcon->setObjectName(QStringLiteral("noticeIcon"));
	m_noticeIcon->setAlignment(Qt::AlignTop);
	noticeRow->addWidget(m_noticeIcon);
	m_noticeLabel = new QLabel;
	m_noticeLabel->setObjectName(QStringLiteral("noticeText"));
	m_noticeLabel->setWordWrap(true);
	m_noticeLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
	noticeRow->addWidget(m_noticeLabel, 1);
	m_noticeDetailsButton = new QPushButton(QStringLiteral("Details"));
	m_noticeDetailsButton->setObjectName(QStringLiteral("noticeDetailsButton"));
	m_noticeDetailsButton->setVisible(false);
	noticeRow->addWidget(m_noticeDetailsButton);
	m_retrySaveButton = new QPushButton(QStringLiteral("Retry Save"));
	m_retrySaveButton->setObjectName(QStringLiteral("retrySave"));
	m_retrySaveButton->setVisible(false);
	noticeRow->addWidget(m_retrySaveButton);
	m_retryAreaButton = new QPushButton(QStringLiteral("Retry"));
	m_retryAreaButton->setObjectName(QStringLiteral("retryCaptureArea"));
	m_retryAreaButton->setVisible(false);
	noticeRow->addWidget(m_retryAreaButton);
	noticeLayout->addLayout(noticeRow);
	m_noticeDetails = new QLabel;
	m_noticeDetails->setObjectName(QStringLiteral("noticeDetails"));
	m_noticeDetails->setWordWrap(true);
	m_noticeDetails->setTextInteractionFlags(Qt::TextSelectableByMouse);
	m_noticeDetails->setVisible(false);
	noticeLayout->addWidget(m_noticeDetails);
	layout->addWidget(m_noticeBanner);
	connect(
		m_retrySaveButton,
		&QPushButton::clicked,
		this,
		[this]()
		{
			deck::Command command;
			command.m_type = deck::CommandType::RetrySave;
			execute(command);
		}
	);
	connect(m_retryAreaButton, &QPushButton::clicked, this, &MainWindow::onRetryCaptureArea);
	connect(
		m_noticeDetailsButton,
		&QPushButton::clicked,
		this,
		[this]()
		{
			const bool shown = !m_noticeDetails->isVisible();
			m_noticeDetails->setVisible(shown);
			m_noticeDetailsButton->setText(
				shown ? QStringLiteral("Hide details") : QStringLiteral("Details")
			);
		}
	);

	auto* content = new QHBoxLayout;
	auto* feedColumn = new QVBoxLayout;
	auto* feedHeading = new QLabel(QStringLiteral("Session log"));
	QFont headingFont = feedHeading->font();
	headingFont.setBold(true);
	feedHeading->setFont(headingFont);
	feedColumn->addWidget(feedHeading);
	m_feed = new QListWidget;
	m_feed->setWordWrap(true);
	feedColumn->addWidget(m_feed, 1);
	content->addLayout(feedColumn, 3);

	auto* historyColumn = new QVBoxLayout;
	auto* historyHeading = new QLabel(QStringLiteral("Native session history (read-only)"));
	historyHeading->setFont(headingFont);
	historyColumn->addWidget(historyHeading);
	m_history = new QListWidget;
	historyColumn->addWidget(m_history, 1);
	m_historyDetail = new QTextBrowser;
	m_historyDetail->setMaximumHeight(180);
	historyColumn->addWidget(m_historyDetail);
	content->addLayout(historyColumn, 2);
	layout->addLayout(content, 1);

	connect(m_startButton, &QPushButton::clicked, this, &MainWindow::onStart);
	connect(m_endButton, &QPushButton::clicked, this, &MainWindow::onEnd);
	connect(m_noteButton, &QPushButton::clicked, this, &MainWindow::onNote);
	connect(m_positiveButton, &QPushButton::clicked, this, &MainWindow::onPositive);
	connect(m_screenshotButton, &QPushButton::clicked, this, &MainWindow::onScreenshot);
	connect(m_bookmarkButton, &QPushButton::clicked, this, &MainWindow::onBookmark);
	connect(m_bugButton, &QPushButton::clicked, this, &MainWindow::onBug);
	connect(m_drawButton, &QPushButton::clicked, this, &MainWindow::onDraw);
	connect(m_reportButton, &QPushButton::clicked, this, &MainWindow::onReport);
	connect(m_hideButton, &QPushButton::clicked, this, &MainWindow::onHide);
	connect(m_settingsButton, &QPushButton::clicked, this, &MainWindow::onSettings);
	connect(quit, &QPushButton::clicked, this, &MainWindow::onQuit);
	connect(m_history, &QListWidget::itemSelectionChanged, this, &MainWindow::onHistorySelected);
	connect(m_editProjectButton, &QPushButton::clicked, this, &MainWindow::openEditProject);
	connect(m_manageProjectsButton, &QPushButton::clicked, this, &MainWindow::openManageProjects);
	connect(m_captureAreaButton, &QPushButton::clicked, this, &MainWindow::onCaptureAreaClicked);
	connect(m_clearAreaButton, &QPushButton::clicked, this, &MainWindow::onClearCaptureArea);
	connect(
		m_createFirstProjectButton, &QPushButton::clicked, this, &MainWindow::openCreateProject
	);
	connect(
		m_importConfigButton, &QPushButton::clicked, this, &MainWindow::openImportConfiguration
	);
	connect(
		m_projectCombo,
		qOverload<int>(&QComboBox::currentIndexChanged),
		this,
		[this](int)
		{
			const QString selected = m_projectCombo->currentData().toString();
			QSettings settings;
			if (selected.isEmpty())
			{
				settings.remove(QStringLiteral("lastProjectId"));
			}
			else
			{
				settings.setValue(QStringLiteral("lastProjectId"), selected);
			}
			if (m_captureAreaConfigurationActive)
			{
				emit captureAreaCancelRequested();
			}
			refresh();
		}
	);
	connect(m_controller, &deck::SessionController::stateChanged, this, &MainWindow::refresh);
	connect(
		m_controller, &deck::SessionController::activeSessionChanged, this, &MainWindow::refresh
	);
	connect(
		m_controller, &deck::SessionController::projectsChanged, this, &MainWindow::reloadProjects
	);
	connect(
		m_controller,
		&deck::SessionController::notification,
		this,
		[this](const QString& text, const QString&)
		{
			setNotice(text);
			refresh();
		}
	);
	connect(
		m_controller,
		&deck::SessionController::errorOccurred,
		this,
		[this](const QString& message)
		{
			setNotice(QStringLiteral("Error: ") + message, true);
		}
	);
	connect(
		m_controller->store(),
		&deck::SessionStore::sessionChanged,
		this,
		[this](const QString&)
		{
			updateHistory();
		}
	);
	auto* timer = new QTimer(this);
	timer->setInterval(500);
	connect(timer, &QTimer::timeout, this, &MainWindow::updateState);
	timer->start();
	setTabOrder(m_projectCombo, m_editProjectButton);
	setTabOrder(m_editProjectButton, m_manageProjectsButton);
	setTabOrder(m_manageProjectsButton, m_captureAreaButton);
	setTabOrder(m_captureAreaButton, m_clearAreaButton);
	reloadProjects();
}

void MainWindow::setCapabilities(bool capture, bool audio, bool draw, bool bug)
{
	m_captureAvailable = capture;
	m_audioAvailable = audio;
	m_drawAvailable = draw;
	m_bugAvailable = bug;
	refresh();
}

void MainWindow::setSharingState(bool sharing, const QString& description)
{
	if (sharing)
	{
		m_sharingLabel->setText(
			QStringLiteral("Capture sharing: ON") +
			(description.isEmpty() ? QString() : QStringLiteral(" · ") + description)
		);
		m_sharingLabel->setStyleSheet(QStringLiteral("color: #baff68; font-weight: bold;"));
	}
	else
	{
		m_sharingLabel->setText(QStringLiteral("Capture sharing: OFF"));
		m_sharingLabel->setStyleSheet(QStringLiteral("color: #8d90a0;"));
	}
}

void MainWindow::setTrayAvailable(bool available)
{
	m_trayAvailable = available;
	m_hideButton->setEnabled(available);
	m_hideButton->setText(available ? QStringLiteral("Hide to tray") : QStringLiteral("No tray"));
}

void MainWindow::prepareQuit()
{
	m_allowClose = true;
}

bool MainWindow::editEveryScreenshot(const QString& projectId) const
{
	QSettings settings;
	return settings.value(QStringLiteral("editEveryScreenshot/") + projectId, false).toBool();
}

void MainWindow::showAndRaise()
{
	showNormal();
	raise();
	activateWindow();
}

void MainWindow::setNotice(const QString& text, bool error, const QString& details)
{
	m_noticeLabel->setText(text);
	m_noticeIcon->setText(error ? QStringLiteral("⚠") : QStringLiteral("ℹ"));
	m_noticeBanner->setStyleSheet(
		QStringLiteral(
			"QFrame#noticeBanner { background-color: %1; border-radius: 6px; }"
			"QLabel#noticeText { color: #ffffff; font-weight: 600; }"
			"QLabel#noticeIcon { color: %2; font-size: 15pt; font-weight: bold; }"
			"QLabel#noticeDetails { color: #ffffff; background-color: %3; border-radius: 4px; "
			"padding: 6px; }"
			"QPushButton#noticeDetailsButton { color: #ffffff; background-color: %3; "
			"border: 1px solid %2; border-radius: 4px; padding: 2px 8px; }"
		)
			.arg(
				error ? QStringLiteral("#7a1c14") : QStringLiteral("#263547"),
				error ? QStringLiteral("#ffd166") : QStringLiteral("#8fd3ff"),
				error ? QStringLiteral("#5b1510") : QStringLiteral("#1b2735")
			)
	);
	m_noticeDetails->setText(details);
	m_noticeDetails->setVisible(false);
	m_noticeDetailsButton->setVisible(!details.isEmpty());
	m_noticeDetailsButton->setText(QStringLiteral("Details"));
	m_retryAreaButton->setVisible(false);
	m_retryAreaProject.clear();
	m_retryAreaBoundary = {};
	m_retryAreaClear = false;
	m_retryAreaGeneration = 0;
	m_noticeBanner->setVisible(
		!text.isEmpty() || !details.isEmpty() || m_retrySaveButton->isVisible()
	);
}

void MainWindow::closeEvent(QCloseEvent* event)
{
	if (!m_allowClose && m_trayAvailable)
	{
		event->ignore();
		hide();
		return;
	}
	event->accept();
	if (!m_allowClose)
	{
		emit quitRequested();
	}
}

deck::CommandResult MainWindow::execute(const deck::Command& command)
{
	deck::Command request = command;
	if (request.m_requestId.isEmpty())
	{
		request.m_requestId = QUuid::createUuid().toString(QUuid::WithoutBraces);
	}
	const deck::CommandResult result = m_controller->execute(request);
	if (!result.m_accepted)
	{
		setNotice(
			QStringLiteral("Action failed: ") +
				(result.m_error.isEmpty() ? QStringLiteral("Unknown error") : result.m_error),
			true
		);
	}
	refresh();
	return result;
}

QString MainWindow::activeProjectId() const
{
	if (const auto* active = m_controller->activeSession())
	{
		return active->m_project;
	}
	return m_projectCombo->currentData().toString();
}

void MainWindow::startCurrentSession()
{
	deck::Command command;
	command.m_type = deck::CommandType::StartSession;
	command.m_project = m_projectCombo->currentData().toString();
	execute(command);
}

void MainWindow::endCurrentSession()
{
	deck::Command command;
	command.m_type = deck::CommandType::EndSession;
	command.m_project = activeProjectId();
	execute(command);
}

void MainWindow::onStart()
{
	startCurrentSession();
}

void MainWindow::onEnd()
{
	endCurrentSession();
}

void MainWindow::onNote()
{
	if (!promptSpeechSetupForDictation())
	{
		return;
	}
	deck::Command command;
	command.m_type = deck::CommandType::ToggleNote;
	command.m_kind = deck::ObservationKind::Observation;
	command.m_project = activeProjectId();
	const auto result = execute(command);
	if (result.m_accepted && m_speechSetup && !m_speechSetup->canTranscribe())
	{
		setNotice(
			QStringLiteral("Recording for later transcription; local transcription is not set up.")
		);
	}
}

void MainWindow::onPositive()
{
	if (!promptSpeechSetupForDictation())
	{
		return;
	}
	deck::Command command;
	command.m_type = deck::CommandType::ToggleNote;
	command.m_kind = deck::ObservationKind::Positive;
	command.m_project = activeProjectId();
	const auto result = execute(command);
	if (result.m_accepted && m_speechSetup && !m_speechSetup->canTranscribe())
	{
		setNotice(
			QStringLiteral("Recording for later transcription; local transcription is not set up.")
		);
	}
}

void MainWindow::onScreenshot()
{
	deck::Command command;
	command.m_type = deck::CommandType::CaptureScreenshot;
	command.m_kind = deck::ObservationKind::Screenshot;
	command.m_project = activeProjectId();
	command.m_editAfterCapture = editEveryScreenshot(activeProjectId());
	execute(command);
}

void MainWindow::onBookmark()
{
	deck::Command command;
	command.m_type = deck::CommandType::CaptureScreenshot;
	command.m_kind = deck::ObservationKind::Bookmark;
	command.m_project = activeProjectId();
	command.m_editAfterCapture = editEveryScreenshot(activeProjectId());
	execute(command);
}

void MainWindow::onBug()
{
	deck::Command command;
	command.m_type = deck::CommandType::ReportBug;
	command.m_project = activeProjectId();
	execute(command);
}

void MainWindow::onDraw()
{
	deck::Command command;
	command.m_type = deck::CommandType::DrawAndSave;
	command.m_kind = deck::ObservationKind::Screenshot;
	command.m_project = activeProjectId();
	command.m_editAfterCapture = true;
	execute(command);
}

void MainWindow::onReport()
{
	showReportPreview();
}

void MainWindow::onHide()
{
	hide();
}

void MainWindow::onQuit()
{
	emit quitRequested();
}

void MainWindow::onSettings()
{
	openSettingsDialog();
}

void MainWindow::reloadProjects()
{
	const QString previous = m_projectCombo->currentData().toString();
	QSettings settings;
	QString preferred = previous;
	if (preferred.isEmpty())
	{
		preferred = settings.value(QStringLiteral("lastProjectId")).toString();
	}
	QMap<QString, int> labelCounts;
	for (const auto& project : m_projects->projects())
	{
		labelCounts[project.m_label] += 1;
	}
	{
		const QSignalBlocker blocker(m_projectCombo);
		m_projectCombo->clear();
		for (const auto& project : m_projects->projects())
		{
			const QString label = labelCounts.value(project.m_label) > 1
				? project.m_label + QStringLiteral(" (") + project.m_id + QStringLiteral(")")
				: project.m_label;
			m_projectCombo->addItem(label, project.m_id);
		}
		int index = preferred.isEmpty() ? -1 : m_projectCombo->findData(preferred);
		if (index < 0 && m_projectCombo->count() > 0)
		{
			index = 0;
		}
		m_projectCombo->setCurrentIndex(index);
	}
	const QString selected = m_projectCombo->currentData().toString();
	if (selected.isEmpty())
	{
		settings.remove(QStringLiteral("lastProjectId"));
	}
	else
	{
		settings.setValue(QStringLiteral("lastProjectId"), selected);
	}
	m_emptyState->setVisible(m_projectCombo->count() == 0);
	refresh();
}

void MainWindow::openCreateProject()
{
	{
		ProjectDialogGuard guard(m_controller);
		runProjectEditor(m_projects, m_controller, QString(), this);
	}
	reloadProjects();
}

void MainWindow::openImportConfiguration()
{
	const QString file = QFileDialog::getOpenFileName(
		this,
		QStringLiteral("Import existing configuration"),
		QDir::currentPath(),
		QStringLiteral("Playtest Deck configuration (*.json);;All files (*)")
	);
	if (file.isEmpty())
	{
		return;
	}
	const deck::CommandResult result = m_controller->importLegacyConfiguration(file);
	if (!result.m_accepted)
	{
		setNotice(
			QStringLiteral("Import failed: ") +
				(result.m_error.isEmpty() ? QStringLiteral("Unknown error") : result.m_error),
			true
		);
		return;
	}
	reloadProjects();
}

void MainWindow::openManageProjects()
{
	{
		ProjectDialogGuard guard(m_controller);
		ProjectManagerDialog dialog(m_projects, m_controller, activeProjectId(), this);
		dialog.exec();
	}
	reloadProjects();
}

void MainWindow::openEditProject()
{
	const QString projectId = activeProjectId();
	if (projectId.isEmpty())
	{
		setNotice(QStringLiteral("Select a project first."));
		return;
	}
	openProjectEditor(projectId);
}

void MainWindow::openProjectEditor(const QString& projectId)
{
	if (projectId.isEmpty() || !m_projects->project(projectId))
	{
		setNotice(QStringLiteral("Select a project first."), true);
		return;
	}
	const deck::ProjectConflict conflict =
		m_controller->projectConflict(projectId, deck::ProjectAction::EditMetadata);
	if (conflict.m_blocked)
	{
		setNotice(conflict.m_reason, true);
		return;
	}
	{
		ProjectDialogGuard guard(m_controller);
		runProjectEditor(m_projects, m_controller, projectId, this);
	}
	reloadProjects();
}

void MainWindow::setSpeechSetup(deck::SpeechSetupController* setup)
{
	m_speechSetup = setup;
}

void MainWindow::openSettingsDialog()
{
	QDialog dialog(this);
	dialog.setWindowTitle(QStringLiteral("Playtest Deck settings"));
	dialog.resize(720, 560);
	auto* outer = new QVBoxLayout(&dialog);
	auto* scroll = new QScrollArea;
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	auto* content = new QWidget;
	auto* layout = new QVBoxLayout(content);
	auto* form = new QFormLayout;
	form->addRow(QStringLiteral("Native configuration"), new QLabel(m_projects->configPath()));
	form->addRow(
		QStringLiteral("Native output directory"), new QLabel(m_projects->outputDirectory())
	);
	if (!m_projects->legacyOutputDirectory().isEmpty())
	{
		form->addRow(
			QStringLiteral("Legacy output (read-only)"),
			new QLabel(m_projects->legacyOutputDirectory())
		);
	}
	form->addRow(
		QStringLiteral("Local UI preferences"),
		new QLabel(QStringLiteral("Stored with QSettings, separate from project state."))
	);
	auto* microphone = new QComboBox;
	microphone->setObjectName(QStringLiteral("microphoneSelector"));
	microphone->addItem(QStringLiteral("System default"), QString());
	for (const auto& device : deck::AudioRecorder::inputDevices())
	{
		microphone->addItem(
			device.m_description +
				(device.m_isDefault ? QStringLiteral(" (system default)") : QString()),
			device.m_id
		);
	}
	const QString configuredDevice = m_projects->recording().m_audioDeviceId;
	int microphoneIndex = configuredDevice.isEmpty() ? 0 : microphone->findData(configuredDevice);
	if (microphoneIndex < 0)
	{
		microphone->addItem(
			QStringLiteral("Configured device (not currently connected)"), configuredDevice
		);
		microphoneIndex = microphone->count() - 1;
	}
	microphone->setCurrentIndex(microphoneIndex);
	form->addRow(QStringLiteral("Microphone"), microphone);
	form->addRow(
		QStringLiteral("Recording limit"),
		new QLabel(QStringLiteral("%1 seconds").arg(m_projects->recording().m_maxSeconds))
	);
	connect(
		microphone,
		qOverload<int>(&QComboBox::currentIndexChanged),
		&dialog,
		[this, microphone](int)
		{
			deck::RecordingConfig recording = m_projects->recording();
			recording.m_audioDeviceId = microphone->currentData().toString();
			QString error;
			if (!m_projects->updateRecording(recording, &error))
			{
				QMessageBox::warning(microphone, QStringLiteral("Microphone"), error);
			}
		}
	);
	layout->addLayout(form);
	QSettings settings;
	const QString projectId = m_projectCombo->currentData().toString();
	auto* editEvery = new QPushButton(
		projectId.isEmpty() ? QStringLiteral("Select a project to configure screenshot editing.")
			: settings.value(QStringLiteral("editEveryScreenshot/") + projectId, false).toBool()
			? QStringLiteral("Edit every screenshot: ON (click to disable)")
			: QStringLiteral("Edit every screenshot: OFF (click to enable)")
	);
	editEvery->setObjectName(QStringLiteral("settingsEditEveryScreenshot"));
	editEvery->setEnabled(!projectId.isEmpty());
	connect(
		editEvery,
		&QPushButton::clicked,
		&dialog,
		[&settings, &dialog, projectId, editEvery]()
		{
			if (projectId.isEmpty())
			{
				return;
			}
			const bool current =
				settings.value(QStringLiteral("editEveryScreenshot/") + projectId, false).toBool();
			settings.setValue(QStringLiteral("editEveryScreenshot/") + projectId, !current);
			editEvery->setText(
				!current ? QStringLiteral("Edit every screenshot: ON (click to disable)")
						 : QStringLiteral("Edit every screenshot: OFF (click to enable)")
			);
		}
	);
	layout->addWidget(editEvery);
	if (m_speechSetup)
	{
		auto* speech = new SpeechSettingsWidget(m_speechSetup, m_projects, content);
		layout->addWidget(speech);
	}
	layout->addStretch(1);
	scroll->setWidget(content);
	outer->addWidget(scroll, 1);
	auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
	connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	outer->addWidget(buttons);
	dialog.exec();
}

bool MainWindow::promptSpeechSetupForDictation()
{
	if (!m_speechSetup || m_speechSetup->state() == deck::SpeechSetupController::State::Ready)
	{
		return true;
	}
	QSettings settings;
	if (settings.value(QStringLiteral("speechPromptSeen"), false).toBool())
	{
		return true;
	}
	QMessageBox box(this);
	box.setIcon(QMessageBox::Information);
	box.setWindowTitle(QStringLiteral("Local transcription"));
	box.setText(QStringLiteral("Local transcription is not set up yet."));
	box.setInformativeText(QStringLiteral(
		"Screenshots, typed bugs and review work without setup. You can record now and "
		"transcribe later, or install local transcription in Settings. Skipping keeps the "
		"recording workflow available without local transcription."
	));
	auto* openSettings =
		box.addButton(QStringLiteral("Open local transcription settings"), QMessageBox::AcceptRole);
	auto* recordLater =
		box.addButton(QStringLiteral("Record for later transcription"), QMessageBox::ActionRole);
	box.addButton(QStringLiteral("Skip"), QMessageBox::RejectRole);
	box.exec();
	settings.setValue(QStringLiteral("speechPromptSeen"), true);
	if (box.clickedButton() == openSettings)
	{
		openSettingsDialog();
		return false;
	}
	if (box.clickedButton() == recordLater)
	{
		return true;
	}
	return false;
}

void MainWindow::onHistorySelected()
{
	const auto selected = m_history->selectedItems();
	if (selected.isEmpty())
	{
		m_historyDetail->clear();
		return;
	}
	const QString key = selected.first()->data(Qt::UserRole).toString();
	const deck::SessionState* session = m_controller->store()->session(key);
	if (!session)
	{
		m_historyDetail->clear();
		return;
	}
	QString detail = QStringLiteral("%1 · %2\nStarted: %3\nStatus: %4\nObservations: %5\n")
						 .arg(session->m_project)
						 .arg(session->m_id)
						 .arg(session->m_startedAt)
						 .arg(deck::sessionStatusName(session->m_status))
						 .arg(session->m_observations.size());
	for (const auto& observation : session->m_observations)
	{
		detail += QStringLiteral("\n#%1 %2 · %3 · %4")
					  .arg(observation.m_id)
					  .arg(deck::observationKindName(observation.m_kind))
					  .arg(observation.m_capturedAt)
					  .arg(
						  observation.m_transcriptStatus == QStringLiteral("none")
							  ? observation.m_recordingStatus
							  : observation.m_transcriptStatus
					  );
		const QString text = observation.m_hasEditedTranscript ? observation.m_editedTranscript
															   : observation.m_transcript;
		if (!text.isEmpty())
		{
			detail += QLatin1Char('\n') + text;
		}
	}
	m_historyDetail->setPlainText(detail);
}

void MainWindow::updateHistory()
{
	const QString selectedKey = m_history->selectedItems().isEmpty()
		? QString()
		: m_history->selectedItems().first()->data(Qt::UserRole).toString();
	QList<deck::SessionState> sessions = m_controller->store()->sessions().values();
	std::sort(
		sessions.begin(),
		sessions.end(),
		[](const deck::SessionState& left, const deck::SessionState& right)
		{
			return left.m_startedAt > right.m_startedAt;
		}
	);
	m_history->clear();
	for (const auto& session : sessions)
	{
		const QString label = QStringLiteral("%1 · %2 · %3 · %4 entries")
								  .arg(session.m_project)
								  .arg(session.m_id)
								  .arg(deck::sessionStatusName(session.m_status))
								  .arg(session.m_observations.size());
		auto* item = new QListWidgetItem(label, m_history);
		item->setData(Qt::UserRole, session.key());
		if (session.key() == selectedKey)
		{
			item->setSelected(true);
		}
	}
	const bool active = m_controller->activeSession() != nullptr;
	m_history->setEnabled(!active);
	if (active)
	{
		m_history->clearSelection();
		m_historyDetail->clear();
	}
}

void MainWindow::updateState()
{
	const QJsonObject status = m_controller->statusJson();
	m_stateLabel->setText(statusText(status));
	const QJsonValue activeValue = status.value(QStringLiteral("active"));
	if (activeValue.isObject())
	{
		const QJsonObject active = activeValue.toObject();
		const QDateTime started = QDateTime::fromString(
			active.value(QStringLiteral("startedAt")).toString(), Qt::ISODateWithMs
		);
		if (!started.isValid())
		{
			const auto* session = m_controller->activeSession();
			if (session)
			{
				const QDateTime parsed =
					QDateTime::fromString(session->m_startedAt, Qt::ISODateWithMs);
				const qint64 seconds = parsed.isValid()
					? qMax<qint64>(0, parsed.secsTo(QDateTime::currentDateTimeUtc()))
					: 0;
				m_elapsedLabel->setText(QStringLiteral("%1:%2:%3")
											.arg(seconds / 3600, 2, 10, QLatin1Char('0'))
											.arg((seconds / 60) % 60, 2, 10, QLatin1Char('0'))
											.arg(seconds % 60, 2, 10, QLatin1Char('0')));
			}
		}
		else
		{
			const qint64 seconds = qMax<qint64>(0, started.secsTo(QDateTime::currentDateTimeUtc()));
			m_elapsedLabel->setText(QStringLiteral("%1:%2:%3")
										.arg(seconds / 3600, 2, 10, QLatin1Char('0'))
										.arg((seconds / 60) % 60, 2, 10, QLatin1Char('0'))
										.arg(seconds % 60, 2, 10, QLatin1Char('0')));
		}
	}
	else
	{
		m_elapsedLabel->setText(QStringLiteral("--:--:--"));
	}
	const QJsonObject latest = status.value(QStringLiteral("latest")).toObject();
	if (!latest.isEmpty())
	{
		m_pendingLabel->setText(QStringLiteral("Notes processing: %1 in session · %2 total")
									.arg(latest.value(QStringLiteral("pending")).toInt())
									.arg(status.value(QStringLiteral("pending")).toInt()));
	}
	else
	{
		m_pendingLabel->setText(QStringLiteral("Notes processing: 0"));
	}
}

void MainWindow::refresh()
{
	const QJsonObject status = m_controller->statusJson();
	const bool active = !status.value(QStringLiteral("active")).isNull() &&
		status.value(QStringLiteral("active")).isObject();
	const QJsonObject recording = status.value(QStringLiteral("recording")).toObject();
	if (active)
	{
		const QJsonObject activeObject = status.value(QStringLiteral("active")).toObject();
		const QString project = activeObject.value(QStringLiteral("project")).toString();
		const int index = m_projectCombo->findData(project);
		if (index >= 0)
		{
			m_projectCombo->setCurrentIndex(index);
		}
	}
	m_projectCombo->setEnabled(!active && m_projectCombo->count() > 0);
	if (m_editProjectButton)
	{
		const QString projectId = activeProjectId();
		m_editProjectButton->setEnabled(
			!projectId.isEmpty() &&
			!m_controller->projectConflict(projectId, deck::ProjectAction::EditMetadata).m_blocked
		);
	}

	QString recordingKind;
	if (!recording.isEmpty())
	{
		const QString recordingId = recording.value(QStringLiteral("id")).toString();
		for (const auto& entry : status.value(QStringLiteral("entries")).toArray())
		{
			const QJsonObject entryObject = entry.toObject();
			if (entryObject.value(QStringLiteral("id")).toString() == recordingId)
			{
				recordingKind = entryObject.value(QStringLiteral("kind")).toString();
				break;
			}
		}
	}
	const bool recordingStopping =
		recording.value(QStringLiteral("state")).toString() == QStringLiteral("stopping");
	const bool noteLive = recordingKind == QStringLiteral("observation");
	const bool positiveLive = recordingKind == QStringLiteral("positive");
	m_startButton->setEnabled(!active && !m_projectCombo->currentData().toString().isEmpty());
	m_endButton->setEnabled(active);
	m_noteButton->setEnabled(
		m_audioAvailable && active &&
		(!recording.isEmpty() ? (noteLive && !recordingStopping) : true)
	);
	m_positiveButton->setEnabled(
		m_audioAvailable && active &&
		(!recording.isEmpty() ? (positiveLive && !recordingStopping) : true)
	);
	m_noteButton->setText(
		noteLive ? QStringLiteral("Stop recording") : QStringLiteral("Record note")
	);
	m_positiveButton->setText(
		positiveLive ? QStringLiteral("Stop recording") : QStringLiteral("Record win")
	);
	m_screenshotButton->setEnabled(m_captureAvailable && active);
	m_bookmarkButton->setEnabled(m_captureAvailable && active);
	m_bugButton->setEnabled(m_bugAvailable && active);
	m_drawButton->setEnabled(m_drawAvailable && active);
	const QJsonValue latestValue = status.value(QStringLiteral("latest"));
	m_reportButton->setEnabled(latestValue.isObject());
	m_retrySaveButton->setVisible(m_controller->retrySavePending());
	if (m_retrySaveButton->isVisible())
	{
		m_noticeBanner->setVisible(true);
	}

	const QString signature =
		QString::fromUtf8(QJsonDocument(status.value(QStringLiteral("entries")).toArray()).toJson()
		);
	if (m_feed->property("signature").toString() != signature)
	{
		m_feed->setProperty("signature", signature);
		m_feed->clear();
		const QJsonArray entries = status.value(QStringLiteral("entries")).toArray();
		if (entries.isEmpty())
		{
			m_feed->addItem(QStringLiteral("Your screenshots and spoken notes will appear here."));
		}
		for (int index = entries.size() - 1; index >= 0; --index)
		{
			m_feed->addItem(entryText(entries.at(index).toObject()));
		}
	}
	updateCaptureAreaSummary();
	updateState();
	updateHistory();
}

void MainWindow::resizeEvent(QResizeEvent* event)
{
	QWidget::resizeEvent(event);
	updateCaptureAreaSummary();
}

void MainWindow::setCaptureAreaConfigurationActive(bool active, const QString& projectId)
{
	m_captureAreaConfigurationActive = active;
	m_captureAreaConfigurationProject = active ? projectId : QString();
	if (active)
	{
		const auto project = m_projects->project(projectId);
		const QString label = project && !project->m_label.isEmpty() ? project->m_label : projectId;
		setNotice(QStringLiteral("Selecting a capture area for %1. Confirm or cancel before it "
								 "replaces the saved area.")
					  .arg(label));
	}
	updateCaptureAreaSummary();
}

void MainWindow::captureAreaConfigurationFinished(
	const QString& projectId,
	bool accepted,
	const deck::CaptureBoundaryConfig& boundary,
	const QString& error
)
{
	setCaptureAreaConfigurationActive(false, projectId);
	if (accepted)
	{
		const auto project = m_projects->project(projectId);
		const QString label = project && !project->m_label.isEmpty() ? project->m_label : projectId;
		setNotice(QStringLiteral("Capture area updated for %1.").arg(label));
		return;
	}
	if (!error.isEmpty())
	{
		showCaptureAreaRetry(projectId, boundary, false, m_areaRequestGeneration, error);
	}
}

void MainWindow::showCaptureAreaRetry(
	const QString& projectId,
	const deck::CaptureBoundaryConfig& boundary,
	bool clear,
	quint64 generation,
	const QString& error
)
{
	setNotice(error, true);
	m_retryAreaProject = projectId;
	m_retryAreaBoundary = boundary;
	m_retryAreaClear = clear;
	m_retryAreaGeneration = generation;
	m_retryAreaButton->setVisible(true);
	m_noticeBanner->setVisible(true);
}

void MainWindow::onCaptureAreaClicked()
{
	if (!m_captureAvailable)
	{
		setNotice(
			QStringLiteral("Capture is not available in this build. Project editing and "
						   "clearing the saved area remain available."),
			true
		);
		return;
	}
	const QString projectId = activeProjectId();
	if (projectId.isEmpty() || !m_projects->project(projectId))
	{
		setNotice(QStringLiteral("Select a project first."), true);
		return;
	}
	m_areaRequestGeneration = m_controller->projectBoundaryGeneration(projectId);
	emit captureAreaRequested(projectId);
}

void MainWindow::onClearCaptureArea()
{
	const QString projectId = activeProjectId();
	if (projectId.isEmpty())
	{
		return;
	}
	const quint64 generation = m_controller->projectBoundaryGeneration(projectId);
	QString error;
	if (!m_controller->clearProjectBoundary(projectId, &error))
	{
		showCaptureAreaRetry(
			projectId,
			{},
			true,
			generation,
			error.isEmpty() ? QStringLiteral("Could not clear capture area.") : error
		);
		return;
	}
	setNotice(QStringLiteral("Capture area cleared. The next screenshot will ask for a new area."));
	updateCaptureAreaSummary();
}

void MainWindow::onRetryCaptureArea()
{
	if (m_retryAreaProject.isEmpty())
	{
		return;
	}
	const QString projectId = m_retryAreaProject;
	const bool clear = m_retryAreaClear;
	const deck::CaptureBoundaryConfig boundary = m_retryAreaBoundary;
	const quint64 generation = m_retryAreaGeneration;
	QString error;
	const bool ok = clear
		? m_controller->clearProjectBoundary(projectId, &error)
		: m_controller->setProjectBoundary(projectId, boundary, generation, &error);
	if (!ok)
	{
		showCaptureAreaRetry(
			projectId,
			boundary,
			clear,
			generation,
			error.isEmpty() ? QStringLiteral("Could not save capture area.") : error
		);
		return;
	}
	m_retryAreaProject.clear();
	m_retryAreaButton->setVisible(false);
	setNotice(
		clear ? QStringLiteral("Capture area cleared. The next screenshot will ask for a "
							   "new area.")
			  : QStringLiteral("Capture area updated.")
	);
	updateCaptureAreaSummary();
}

void MainWindow::updateCaptureAreaSummary()
{
	if (!m_captureAreaButton || !m_captureAreaLabel || !m_clearAreaButton)
	{
		return;
	}
	const QString projectId = activeProjectId();
	const bool hasProject = !projectId.isEmpty() && m_projects->project(projectId).has_value();
	const auto boundary = hasProject ? m_projects->boundary(projectId) : std::nullopt;
	const bool valid = boundary.has_value() && boundary->isValid();
	m_captureAreaButton->setEnabled(
		hasProject && m_captureAvailable && !m_captureAreaConfigurationActive
	);
	m_captureAreaButton->setText(
		valid ? QStringLiteral("Change capture area…") : QStringLiteral("Set capture area…")
	);
	if (!m_captureAvailable)
	{
		m_captureAreaButton->setToolTip(QStringLiteral(
			"Capture is not available in this build. Project editing and clearing the saved "
			"area remain available."
		));
	}
	else if (m_captureAreaConfigurationActive)
	{
		m_captureAreaButton->setToolTip(QStringLiteral("Selecting a capture area…"));
	}
	else
	{
		m_captureAreaButton->setToolTip(QString());
	}
	m_clearAreaButton->setEnabled(hasProject && valid && !m_captureAreaConfigurationActive);
	QString fullText;
	QString details;
	if (m_captureAreaConfigurationActive)
	{
		fullText = QStringLiteral("Selecting capture area…");
		details =
			QStringLiteral("Confirm or cancel the preview before it replaces the saved area.");
	}
	else if (!valid)
	{
		fullText = QStringLiteral("Choose an area before your first screenshot");
		details = QStringLiteral(
			"Set capture area selects the source, source-pixel rectangle and full-window mode "
			"for this project."
		);
	}
	else
	{
		const int width = boundary->m_rectangle.width();
		const int height = boundary->m_rectangle.height();
		const QString source =
			boundary->m_sourceHint.isEmpty() ? QStringLiteral("Source") : boundary->m_sourceHint;
		fullText = QStringLiteral("%1 · %2 × %3 px · %4")
					   .arg(source)
					   .arg(width)
					   .arg(height)
					   .arg(
						   boundary->m_fullWindow ? QStringLiteral("Full window")
												  : QStringLiteral("Rectangle")
					   );
		details = QStringLiteral("%1 · %2\nSource-pixel bounds: %3, %4 · %5 × %6 px · %7 × %8 "
								 "px source · scale %9")
					  .arg(boundary->m_sourceKind, boundary->m_sourceHint)
					  .arg(boundary->m_rectangle.x())
					  .arg(boundary->m_rectangle.y())
					  .arg(boundary->m_rectangle.width())
					  .arg(boundary->m_rectangle.height())
					  .arg(boundary->m_pixelWidth)
					  .arg(boundary->m_pixelHeight)
					  .arg(boundary->m_scale);
	}
	m_captureAreaFullText = fullText;
	const int available = qMax(80, m_captureAreaLabel->width());
	m_captureAreaLabel->setText(
		m_captureAreaLabel->fontMetrics().elidedText(fullText, Qt::ElideRight, available)
	);
	m_captureAreaLabel->setToolTip(valid ? (fullText + QLatin1Char('\n') + details) : details);
	m_captureAreaLabel->setAccessibleName(fullText);
	m_captureAreaLabel->setAccessibleDescription(details);
	m_captureAreaLabel->setProperty("fullText", fullText);
}

void MainWindow::showReportPreview()
{
	const auto* latest = m_controller->latestSession();
	if (!latest)
	{
		setNotice(QStringLiteral("No report exists yet."));
		return;
	}
	const QString directory = m_controller->store()->directoryFor(*latest);
	deck::ReportExporter exporter;
	QString exportError;
	if (!exporter.exportSession(*latest, directory, {}, &exportError))
	{
		setNotice(QStringLiteral("Could not export report: ") + exportError, true);
		return;
	}
	QFile report(QDir(directory).filePath(QStringLiteral("REPORT.md")));
	if (!report.open(QIODevice::ReadOnly))
	{
		setNotice(QStringLiteral("Portable report is not available yet for this session."));
		return;
	}
	QDialog dialog(this);
	dialog.setWindowTitle(QStringLiteral("Playtest report"));
	dialog.resize(760, 620);
	auto* layout = new QVBoxLayout(&dialog);
	auto* text = new QTextBrowser;
	text->setPlainText(QString::fromUtf8(report.readAll()));
	layout->addWidget(text);
	auto* close = new QDialogButtonBox(QDialogButtonBox::Close);
	connect(close, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	layout->addWidget(close);
	dialog.exec();
}
