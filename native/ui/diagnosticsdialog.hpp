#pragma once

#include <QDialog>
#include <QJsonArray>
#include <QString>
#include <functional>

#include "../audio/speechsetup.hpp"
#include "../storage/projectstore.hpp"

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QScrollArea;
class QToolButton;

class DiagnosticsDialog : public QDialog
{
	Q_OBJECT
public:
	DiagnosticsDialog(
		deck::ProjectStore* projects,
		deck::SpeechSetupController* speechSetup,
		std::function<QString()> startupStatus,
		std::function<bool(bool, QString*)> startupToggle,
		QWidget* parent = nullptr,
		std::function<QJsonArray()> activityProvider = {}
	);

public slots:
	void refresh();
	void checkWorker();
	void restoreModel();
	void generateLaunchers();
	void enableStartup();
	void disableStartup();

private:
	void updateTechnicalDetails();
	void copyDetails();
	QString projectActivityText() const;
	QString technicalDetails() const;

	deck::ProjectStore* m_projects;
	deck::SpeechSetupController* m_speechSetup;
	std::function<QString()> m_startupStatus;
	std::function<bool(bool, QString*)> m_startupToggle;
	std::function<QJsonArray()> m_activityProvider;
	QLabel* m_config;
	QLabel* m_projectActivity;
	QLabel* m_worker;
	QLabel* m_workerResult;
	QLabel* m_devices;
	QLabel* m_capture;
	QLabel* m_launchers;
	QLabel* m_startup;
	QPlainTextEdit* m_details;
	QToolButton* m_detailsToggle;
	QPushButton* m_check;
	QPushButton* m_restore;
	QPushButton* m_copy;
};
