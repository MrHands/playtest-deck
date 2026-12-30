#pragma once

#include <QWidget>

#include "../audio/speechsetup.hpp"

class QLabel;
class QProgressBar;
class QPushButton;

class SpeechSettingsWidget : public QWidget
{
	Q_OBJECT
public:
	SpeechSettingsWidget(
		deck::SpeechSetupController* setup, deck::ProjectStore* projects, QWidget* parent = nullptr
	);

	void refresh();
	void installWithConsent();
	static bool confirmInstall(deck::SpeechSetupController* setup, QWidget* parent, bool restore);

private:
	void chooseCustomWorker();
	void useInstalledRuntime();
	void importLocalModel();
	void primaryAction();

	deck::SpeechSetupController* m_setup;
	deck::ProjectStore* m_projects;
	QLabel* m_state;
	QLabel* m_details;
	QLabel* m_progressLabel;
	QProgressBar* m_progress;
	QPushButton* m_primary;
	QPushButton* m_cancel;
	QPushButton* m_import;
	QPushButton* m_copy;
	QPushButton* m_useInstalled;
};
