#pragma once

#include <QWidget>

#include "projectstore.hpp"
#include "sessioncontroller.hpp"

class QComboBox;
class QFrame;
class QLabel;
class QListWidget;
class QPushButton;
class QTextBrowser;
class QWidget;

namespace deck
{
	class SpeechSetupController;
}

class MainWindow : public QWidget
{
	Q_OBJECT
public:
	MainWindow(
		deck::ProjectStore* projects, deck::SessionController* controller, QWidget* parent = nullptr
	);

	void setCapabilities(bool capture, bool audio, bool draw, bool bug);
	void setSharingState(bool sharing, const QString& description);
	void setTrayAvailable(bool available);
	void setSpeechSetup(deck::SpeechSetupController* setup);
	void prepareQuit();
	bool editEveryScreenshot(const QString& projectId) const;
	void refresh();

public slots:
	void showAndRaise();
	void startCurrentSession();
	void endCurrentSession();
	void openSettingsDialog();

signals:
	void quitRequested();
	void diagnosticsRequested();

protected:
	void closeEvent(QCloseEvent* event) override;

private slots:
	void onStart();
	void onEnd();
	void onNote();
	void onPositive();
	void onScreenshot();
	void onBookmark();
	void onBug();
	void onDraw();
	void onReport();
	void onHide();
	void onQuit();
	void onSettings();
	void onHistorySelected();

private:
	deck::CommandResult execute(const deck::Command& command);
	void updateState();
	void updateHistory();
	void showReportPreview();
	void reloadProjects();
	void openCreateProject();
	void openImportConfiguration();
	void openManageProjects();
	void openEditProject();
	void openProjectEditor(const QString& projectId);
	bool promptSpeechSetupForDictation();
	QString activeProjectId() const;
	void setNotice(const QString& text, bool error = false, const QString& details = QString());

	deck::ProjectStore* m_projects;
	deck::SessionController* m_controller;
	deck::SpeechSetupController* m_speechSetup = nullptr;
	QComboBox* m_projectCombo;
	QLabel* m_stateLabel;
	QLabel* m_elapsedLabel;
	QLabel* m_pendingLabel;
	QLabel* m_sharingLabel;
	QFrame* m_noticeBanner;
	QLabel* m_noticeIcon;
	QLabel* m_noticeLabel;
	QLabel* m_noticeDetails;
	QPushButton* m_noticeDetailsButton;
	QPushButton* m_startButton;
	QPushButton* m_noteButton;
	QPushButton* m_screenshotButton;
	QPushButton* m_endButton;
	QPushButton* m_bugButton;
	QPushButton* m_positiveButton;
	QPushButton* m_bookmarkButton;
	QPushButton* m_reportButton;
	QPushButton* m_drawButton;
	QPushButton* m_hideButton;
	QPushButton* m_settingsButton;
	QPushButton* m_retrySaveButton;
	QPushButton* m_editProjectButton;
	QPushButton* m_manageProjectsButton;
	QPushButton* m_createFirstProjectButton;
	QPushButton* m_importConfigButton;
	QWidget* m_emptyState;
	QListWidget* m_feed;
	QListWidget* m_history;
	QTextBrowser* m_historyDetail;
	bool m_captureAvailable = false;
	bool m_audioAvailable = false;
	bool m_drawAvailable = false;
	bool m_bugAvailable = false;
	bool m_trayAvailable = true;
	bool m_allowClose = false;
};
