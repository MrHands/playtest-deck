#pragma once

#include <QDialog>
#include <QString>
#include <functional>

#include "../storage/projectstore.hpp"

class QLabel;
class QPlainTextEdit;
class QProcess;
class QPushButton;
class QTextBrowser;

class DiagnosticsDialog : public QDialog
{
	Q_OBJECT
public:
	DiagnosticsDialog(
		deck::ProjectStore* projects,
		std::function<QString()> startupStatus,
		std::function<bool(bool, QString*)> startupToggle,
		QWidget* parent = nullptr
	);

public slots:
	void refresh();
	void checkWorker();
	void generateLaunchers();
	void enableStartup();
	void disableStartup();

private:
	QString workerScriptPath() const;
	QString setupCommand() const;

	deck::ProjectStore* m_projects;
	std::function<QString()> m_startupStatus;
	std::function<bool(bool, QString*)> m_startupToggle;
	QLabel* m_config;
	QLabel* m_worker;
	QLabel* m_workerResult;
	QLabel* m_devices;
	QLabel* m_capture;
	QLabel* m_launchers;
	QLabel* m_startup;
	QPlainTextEdit* m_setup;
	QPushButton* m_check;
	QProcess* m_process;
};
