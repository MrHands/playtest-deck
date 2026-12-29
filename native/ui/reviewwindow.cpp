#include <QAudioOutput>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMediaPlayer>
#include <QMessageBox>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include "../storage/reportexporter.hpp"
#include "imageeditordialog.hpp"
#include "reviewwindow.hpp"
#include "stroke.hpp"

namespace
{
	QIcon thumbnailFor(const QString& path)
	{
		if (path.isEmpty() || !QFileInfo::exists(path))
		{
			return {};
		}
		const QImage image(path);
		if (image.isNull())
		{
			return {};
		}
		return QIcon(
			QPixmap::fromImage(image.scaled(96, 72, Qt::KeepAspectRatio, Qt::SmoothTransformation))
		);
	}
} // namespace

ReviewWindow::ReviewWindow(
	deck::ProjectStore* projects, deck::SessionController* controller, QWidget* parent
)
	: QWidget(parent), m_projects(projects), m_controller(controller)
{
	setWindowTitle(QStringLiteral("Playtest Deck review"));
	resize(1100, 760);
	auto* layout = new QVBoxLayout(this);
	auto* top = new QHBoxLayout;
	m_header = new QLabel;
	QFont font = m_header->font();
	font.setPointSize(13);
	font.setBold(true);
	m_header->setFont(font);
	top->addWidget(m_header, 1);
	m_openFolder = new QPushButton(QStringLiteral("Open Folder"));
	top->addWidget(m_openFolder);
	layout->addLayout(top);
	auto* splitter = new QSplitter;
	m_sessions = new QListWidget;
	m_sessions->setMinimumWidth(220);
	m_observations = new QListWidget;
	m_observations->setMinimumWidth(220);
	splitter->addWidget(m_sessions);
	splitter->addWidget(m_observations);
	auto* detail = new QWidget;
	auto* detailLayout = new QVBoxLayout(detail);
	m_images = new QListWidget;
	m_images->setMaximumHeight(130);
	m_images->setViewMode(QListView::IconMode);
	m_images->setIconSize(QSize(96, 72));
	m_images->setResizeMode(QListView::Adjust);
	detailLayout->addWidget(m_images);
	m_imagePreview = new QLabel(QStringLiteral("No image selected"));
	m_imagePreview->setMinimumHeight(220);
	m_imagePreview->setAlignment(Qt::AlignCenter);
	m_imagePreview->setStyleSheet(QStringLiteral("background: #14161f; color: #8d90a0;"));
	detailLayout->addWidget(m_imagePreview, 1);
	auto* buttons = new QHBoxLayout;
	m_editStrokes = new QPushButton(QStringLiteral("Edit strokes"));
	m_play = new QPushButton(QStringLiteral("Play audio"));
	m_retry = new QPushButton(QStringLiteral("Retry transcription"));
	buttons->addWidget(m_editStrokes);
	buttons->addWidget(m_play);
	buttons->addWidget(m_retry);
	buttons->addStretch(1);
	detailLayout->addLayout(buttons);
	auto* titleRow = new QHBoxLayout;
	titleRow->addWidget(new QLabel(QStringLiteral("Title:")));
	m_title = new QLineEdit;
	titleRow->addWidget(m_title, 1);
	detailLayout->addLayout(titleRow);
	detailLayout->addWidget(new QLabel(QStringLiteral("Comments")));
	m_comments = new QPlainTextEdit;
	m_comments->setMaximumHeight(110);
	detailLayout->addWidget(m_comments);
	detailLayout->addWidget(
		new QLabel(QStringLiteral("Transcript (edited text; raw machine text stays in state)"))
	);
	m_transcript = new QPlainTextEdit;
	m_transcript->setMaximumHeight(130);
	detailLayout->addWidget(m_transcript);
	m_saveText = new QPushButton(QStringLiteral("Save text edits"));
	detailLayout->addWidget(m_saveText, 0, Qt::AlignLeft);
	m_message = new QLabel;
	m_message->setWordWrap(true);
	detailLayout->addWidget(m_message);
	splitter->addWidget(detail);
	layout->addWidget(splitter, 1);
	m_player = new QMediaPlayer(this);
	m_audioOutput = new QAudioOutput(this);
	m_player->setAudioOutput(m_audioOutput);
	connect(m_sessions, &QListWidget::itemSelectionChanged, this, &ReviewWindow::onSessionSelected);
	connect(
		m_observations,
		&QListWidget::itemSelectionChanged,
		this,
		&ReviewWindow::onObservationSelected
	);
	connect(m_images, &QListWidget::itemSelectionChanged, this, &ReviewWindow::onImageSelected);
	connect(m_saveText, &QPushButton::clicked, this, &ReviewWindow::onSaveText);
	connect(m_retry, &QPushButton::clicked, this, &ReviewWindow::onRetry);
	connect(m_editStrokes, &QPushButton::clicked, this, &ReviewWindow::onEditStrokes);
	connect(m_play, &QPushButton::clicked, this, &ReviewWindow::onPlay);
	connect(m_openFolder, &QPushButton::clicked, this, &ReviewWindow::onOpenFolder);
	connect(
		m_controller,
		&deck::SessionController::stateChanged,
		this,
		[this]()
		{
			QTimer::singleShot(0, this, &ReviewWindow::reload);
		}
	);
	reload();
}

ReviewWindow::~ReviewWindow()
{
	stopPlayback();
}

void ReviewWindow::stopPlayback()
{
	if (m_player)
	{
		m_player->stop();
	}
	m_currentAudioPath.clear();
	if (m_play)
	{
		m_play->setText(QStringLiteral("Play audio"));
	}
}

void ReviewWindow::reload()
{
	m_entries.clear();
	QStringList skipped;
	const auto nativeSessions =
		deck::SessionReader::readAll(m_projects->outputDirectory(), &skipped);
	for (const auto& read : nativeSessions)
	{
		Entry entry;
		entry.m_read = read;
		entry.m_read.m_readOnly = read.m_schema != 3;
		entry.m_directory =
			QFileInfo(QDir(m_projects->outputDirectory())
						  .absoluteFilePath(read.m_state.key() + QStringLiteral("/session.json")))
				.absolutePath();
		m_entries.append(entry);
	}
	if (!m_projects->legacyOutputDirectory().isEmpty())
	{
		const auto legacySessions =
			deck::SessionReader::readAll(m_projects->legacyOutputDirectory(), &skipped);
		for (auto read : legacySessions)
		{
			read.m_readOnly = true;
			Entry entry;
			entry.m_read = read;
			entry.m_directory =
				QFileInfo(
					QDir(m_projects->legacyOutputDirectory())
						.absoluteFilePath(read.m_state.key() + QStringLiteral("/session.json"))
				)
					.absolutePath();
			// Locate the real directory from the scan when the layout differs from key/id.
			QDirIterator iterator(
				m_projects->legacyOutputDirectory(),
				QStringList{QStringLiteral("session.json")},
				QDir::Files,
				QDirIterator::Subdirectories
			);
			while (iterator.hasNext())
			{
				const QString path = iterator.next();
				const QString dir = QFileInfo(path).absolutePath();
				QString error;
				const auto candidate = deck::SessionReader::readSession(dir, &error);
				if (candidate && candidate->m_state.key() == read.m_state.key() &&
					candidate->m_state.m_startedAt == read.m_state.m_startedAt)
				{
					entry.m_directory = dir;
					break;
				}
			}
			m_entries.append(entry);
		}
	}
	m_sessions->clear();
	int selectedRow = -1;
	for (int index = 0; index < m_entries.size(); ++index)
	{
		const auto& entry = m_entries.at(index);
		const QString label =
			QStringLiteral("%1 · %2 · %3%4")
				.arg(entry.m_read.m_state.m_project)
				.arg(entry.m_read.m_state.m_id)
				.arg(deck::sessionStatusName(entry.m_read.m_state.m_status))
				.arg(entry.m_read.m_readOnly ? QStringLiteral(" · read-only") : QString());
		m_sessions->addItem(label);
		if (entry.m_read.m_state.key() == m_selectedSessionKey)
		{
			selectedRow = index;
		}
	}
	if (selectedRow >= 0)
	{
		m_sessions->setCurrentRow(selectedRow);
	}
	else if (!m_entries.isEmpty())
	{
		m_selectedSessionKey = m_entries.first().m_read.m_state.key();
		m_sessions->setCurrentRow(0);
	}
	onSessionSelected();
	if (skipped.isEmpty())
	{
		m_message->clear();
	}
	else
	{
		m_message->setText(
			QStringLiteral("Skipped unsupported or invalid sessions: ") +
			skipped.join(QStringLiteral("; "))
		);
	}
}

const ReviewWindow::Entry* ReviewWindow::currentEntry() const
{
	const int row = m_sessions->currentRow();
	if (row < 0 || row >= m_entries.size())
	{
		return nullptr;
	}
	return &m_entries.at(row);
}

const deck::Observation* ReviewWindow::currentObservation() const
{
	const Entry* entry = currentEntry();
	if (!entry || m_selectedObservationId.isEmpty())
	{
		return nullptr;
	}
	return entry->m_read.m_state.observation(m_selectedObservationId);
}

const deck::ScreenshotRecord* ReviewWindow::currentScreenshot() const
{
	const deck::Observation* observation = currentObservation();
	if (!observation)
	{
		return nullptr;
	}
	for (const auto& shot : observation->m_screenshots)
	{
		if (shot.m_id == m_selectedScreenshotId)
		{
			return &shot;
		}
	}
	return nullptr;
}

void ReviewWindow::onSessionSelected()
{
	stopPlayback();
	const Entry* entry = currentEntry();
	m_observations->clear();
	m_images->clear();
	m_imagePreview->clear();
	if (!entry)
	{
		m_header->setText(QStringLiteral("No sessions"));
		return;
	}
	m_selectedSessionKey = entry->m_read.m_state.key();
	const auto& state = entry->m_read.m_state;
	m_header->setText(
		QStringLiteral("%1 · %2 · %3%4")
			.arg(state.m_label)
			.arg(state.m_id)
			.arg(deck::sessionStatusName(state.m_status))
			.arg(entry->m_read.m_readOnly ? QStringLiteral(" · read-only legacy view") : QString())
	);
	for (const auto& observation : state.m_observations)
	{
		QIcon icon;
		for (const auto& shot : observation.m_screenshots)
		{
			const QString path = QDir(entry->m_directory).absoluteFilePath(shot.m_path);
			if (QFileInfo::exists(path))
			{
				icon = thumbnailFor(path);
				if (!icon.isNull())
				{
					break;
				}
			}
		}
		auto* item = new QListWidgetItem(
			icon,
			QStringLiteral("#%1 %2 · %3 · %4")
				.arg(observation.m_id)
				.arg(deck::observationKindName(observation.m_kind))
				.arg(
					observation.m_transcriptStatus == QStringLiteral("none")
						? observation.m_recordingStatus
						: observation.m_transcriptStatus
				)
				.arg(
					observation.m_screenshots.isEmpty()
						? QStringLiteral("no image")
						: QStringLiteral("%1 image(s)").arg(observation.m_screenshots.size())
				),
			m_observations
		);
		item->setData(Qt::UserRole, observation.m_id);
	}
	int selected = -1;
	for (int index = 0; index < m_observations->count(); ++index)
	{
		if (m_observations->item(index)->data(Qt::UserRole).toString() == m_selectedObservationId)
		{
			selected = index;
			break;
		}
	}
	if (selected >= 0)
	{
		m_observations->setCurrentRow(selected);
	}
	else if (m_observations->count() > 0)
	{
		m_observations->setCurrentRow(0);
	}
	onObservationSelected();
}

void ReviewWindow::onObservationSelected()
{
	stopPlayback();
	const Entry* entry = currentEntry();
	const auto selected = m_observations->selectedItems();
	m_images->clear();
	m_imagePreview->clear();
	if (!entry || selected.isEmpty())
	{
		m_selectedObservationId.clear();
		return;
	}
	m_selectedObservationId = selected.first()->data(Qt::UserRole).toString();
	const deck::Observation* observation = currentObservation();
	if (!observation)
	{
		return;
	}
	const bool editable = !entry->m_read.m_readOnly;
	m_title->setEnabled(editable);
	m_comments->setEnabled(editable);
	m_transcript->setEnabled(editable);
	m_saveText->setEnabled(editable);
	m_editStrokes->setEnabled(editable);
	m_title->setText(observation->m_title);
	m_comments->setPlainText(observation->m_comments);
	m_transcript->setPlainText(
		observation->m_hasEditedTranscript ? observation->m_editedTranscript
										   : observation->m_transcript
	);
	m_retry->setEnabled(
		editable && observation->m_transcriptStatus == QStringLiteral("failed") &&
		observation->m_recordingStatus == QStringLiteral("saved")
	);
	for (const auto& shot : observation->m_screenshots)
	{
		const QString path = QDir(entry->m_directory).absoluteFilePath(shot.m_path);
		auto* item = new QListWidgetItem(
			thumbnailFor(path),
			QStringLiteral("%1 · %2")
				.arg(deck::observationKindName(shot.m_kind))
				.arg(shot.m_status),
			m_images
		);
		item->setData(Qt::UserRole, shot.m_id);
	}
	if (m_images->count() > 0)
	{
		m_images->setCurrentRow(0);
	}
	onImageSelected();
	const QString audioPath = audioPathFor(*observation);
	m_play->setEnabled(!audioPath.isEmpty());
	m_currentAudioPath = audioPath;
}

void ReviewWindow::onImageSelected()
{
	const Entry* entry = currentEntry();
	const auto selected = m_images->selectedItems();
	if (!entry || selected.isEmpty())
	{
		m_selectedScreenshotId.clear();
		m_imagePreview->clear();
		m_editStrokes->setEnabled(false);
		return;
	}
	m_selectedScreenshotId = selected.first()->data(Qt::UserRole).toString();
	const deck::ScreenshotRecord* shot = currentScreenshot();
	if (!shot)
	{
		return;
	}
	const QString imagePath = QDir(entry->m_directory).absoluteFilePath(shot->m_path);
	const QImage image(imagePath);
	if (image.isNull())
	{
		m_imagePreview->setText(
			shot->m_error.isEmpty() ? QStringLiteral("Image unavailable") : shot->m_error
		);
	}
	else
	{
		m_imagePreview->setPixmap(QPixmap::fromImage(
			image.scaled(520, 320, Qt::KeepAspectRatio, Qt::SmoothTransformation)
		));
	}
	m_editStrokes->setEnabled(
		!entry->m_read.m_readOnly && shot->m_status == QStringLiteral("saved")
	);
}

QString ReviewWindow::audioPathFor(const deck::Observation& observation) const
{
	const Entry* entry = currentEntry();
	if (!entry)
	{
		return {};
	}
	if (!observation.m_audioPath.isEmpty())
	{
		const QString path = QDir(entry->m_directory).absoluteFilePath(observation.m_audioPath);
		if (QFileInfo::exists(path))
		{
			return path;
		}
	}
	for (const auto& segment : observation.m_audioSegments)
	{
		const QString path = QDir(entry->m_directory).absoluteFilePath(segment.m_path);
		if (segment.m_available && QFileInfo::exists(path))
		{
			return path;
		}
	}
	for (const auto& take : observation.m_takes)
	{
		const QString path = QDir(entry->m_directory).absoluteFilePath(take.m_audioPath);
		if (take.m_audioAvailable && QFileInfo::exists(path))
		{
			return path;
		}
	}
	return {};
}

void ReviewWindow::onSaveText()
{
	const Entry* entry = currentEntry();
	const deck::Observation* observation = currentObservation();
	if (!entry || !observation)
	{
		return;
	}
	const QString key = entry->m_read.m_state.key();
	const QString directory = entry->m_directory;
	const QString observationId = observation->m_id;
	const bool saved = m_controller->updateObservationText(
		key, observationId, m_transcript->toPlainText(), m_comments->toPlainText(), m_title->text()
	);
	if (saved)
	{
		const deck::SessionState* updated = m_controller->store()->session(key);
		deck::ReportExporter exporter;
		QString error;
		if (updated)
		{
			exporter.exportSession(*updated, directory, {}, &error);
		}
		m_message->setText(
			error.isEmpty() ? QStringLiteral("Edits saved; raw machine transcript preserved.")
							: QStringLiteral("Edits saved but export failed: ") + error
		);
	}
	else
	{
		m_message->setText(QStringLiteral("Could not save edits."));
	}
	reload();
}

void ReviewWindow::onRetry()
{
	const Entry* entry = currentEntry();
	const deck::Observation* observation = currentObservation();
	if (!entry || !observation)
	{
		return;
	}
	deck::Command command;
	command.m_type = deck::CommandType::RetryTranscription;
	command.m_project = entry->m_read.m_state.m_project;
	command.m_sessionId = entry->m_read.m_state.m_id;
	command.m_observationId = observation->m_id;
	const auto result = m_controller->execute(command);
	if (!result.m_accepted)
	{
		QMessageBox::warning(this, QStringLiteral("Retry"), result.m_error);
		return;
	}
	m_message->setText(QStringLiteral("Transcription retry queued."));
	reload();
}

void ReviewWindow::onEditStrokes()
{
	const Entry* entry = currentEntry();
	const deck::Observation* observation = currentObservation();
	const deck::ScreenshotRecord* shot = currentScreenshot();
	if (!entry || !observation || !shot || entry->m_read.m_readOnly)
	{
		return;
	}
	const QString originalPath =
		QDir(entry->m_directory)
			.absoluteFilePath(shot->m_originalPath.isEmpty() ? shot->m_path : shot->m_originalPath);
	const QImage original(originalPath);
	if (original.isNull())
	{
		QMessageBox::warning(
			this, QStringLiteral("Edit strokes"), QStringLiteral("Image is unavailable.")
		);
		return;
	}
	QVector<deck::Stroke> strokes;
	if (!shot->m_strokesPath.isEmpty())
	{
		QFile sidecar(QDir(entry->m_directory).absoluteFilePath(shot->m_strokesPath));
		if (sidecar.open(QIODevice::ReadOnly))
		{
			QString error;
			strokes = deck::strokesDocumentFromJson(sidecar.readAll(), &error);
		}
	}
	ImageEditorDialog dialog(original, strokes, this);
	if (dialog.exec() != QDialog::Accepted)
	{
		return;
	}
	QString error;
	if (!m_controller->saveExistingScreenshotEdit(
			entry->m_read.m_state.key(),
			observation->m_id,
			shot->m_id,
			dialog.strokes(),
			dialog.renderedImage(),
			&error
		))
	{
		QMessageBox::warning(this, QStringLiteral("Edit strokes"), error);
		return;
	}
	m_message->setText(QStringLiteral("Saved new image revision; previous revision preserved."));
	reload();
}

void ReviewWindow::onPlay()
{
	if (m_currentAudioPath.isEmpty())
	{
		return;
	}
	if (m_player->playbackState() == QMediaPlayer::PlayingState)
	{
		stopPlayback();
		return;
	}
	m_player->setSource(QUrl::fromLocalFile(m_currentAudioPath));
	m_player->play();
	m_play->setText(QStringLiteral("Stop audio"));
}

void ReviewWindow::onOpenFolder()
{
	const Entry* entry = currentEntry();
	if (!entry)
	{
		return;
	}
	QDesktopServices::openUrl(QUrl::fromLocalFile(entry->m_directory));
}
