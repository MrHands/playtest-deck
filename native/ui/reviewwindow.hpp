#pragma once

#include <QVector>
#include <QWidget>

#include "../core/sessioncontroller.hpp"
#include "../storage/projectstore.hpp"
#include "../storage/sessionreader.hpp"

class QLabel;
class QLineEdit;
class QListWidget;
class QMediaPlayer;
class QAudioOutput;
class QPlainTextEdit;
class QPushButton;

class ReviewWindow : public QWidget
{
	Q_OBJECT
public:
	ReviewWindow(
		deck::ProjectStore* projects, deck::SessionController* controller, QWidget* parent = nullptr
	);
	~ReviewWindow() override;

public slots:
	void reload();

private slots:
	void onSessionSelected();
	void onObservationSelected();
	void onImageSelected();
	void onSaveText();
	void onRetry();
	void onEditStrokes();
	void onPlay();
	void onOpenFolder();

private:
	struct Entry
	{
		deck::ReadSession m_read;
		QString m_directory;
	};

	const Entry* currentEntry() const;
	const deck::Observation* currentObservation() const;
	const deck::ScreenshotRecord* currentScreenshot() const;
	void stopPlayback();
	QString audioPathFor(const deck::Observation& observation) const;

	deck::ProjectStore* m_projects;
	deck::SessionController* m_controller;
	QVector<Entry> m_entries;
	QListWidget* m_sessions;
	QListWidget* m_observations;
	QListWidget* m_images;
	QLabel* m_header;
	QLineEdit* m_title;
	QPlainTextEdit* m_comments;
	QPlainTextEdit* m_transcript;
	QLabel* m_message;
	QLabel* m_imagePreview;
	QPushButton* m_saveText;
	QPushButton* m_retry;
	QPushButton* m_editStrokes;
	QPushButton* m_play;
	QPushButton* m_openFolder;
	QMediaPlayer* m_player;
	QAudioOutput* m_audioOutput;
	QString m_selectedSessionKey;
	QString m_selectedObservationId;
	QString m_selectedScreenshotId;
	QString m_currentAudioPath;
};
