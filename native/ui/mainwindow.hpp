#pragma once

#include <QWidget>

#include "projectstore.hpp"
#include "sessioncontroller.hpp"

class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QTextBrowser;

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
	void execute(const deck::Command& command);
	void updateState();
	void updateHistory();
	void showReportPreview();
	QString activeProjectId() const;

	deck::ProjectStore* m_projects;
	deck::SessionController* m_controller;
	QComboBox* m_projectCombo;
	QLabel* m_stateLabel;
	QLabel* m_elapsedLabel;
	QLabel* m_pendingLabel;
	QLabel* m_sharingLabel;
	QLabel* m_noticeLabel;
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
