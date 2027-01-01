#pragma once

#include <QObject>
#include <QTemporaryDir>

class ProjectTest : public QObject
{
	Q_OBJECT
private slots:
	void initTestCase();
	void editorCreatesValidatesAndClearsBoundary();
	void mainWindowEmptyStateAndProjectSelection();
	void directEditAndManagePreselectProject();
	void mainWindowCaptureAreaControls();
	void mainWindowRetrySaveAppearsAfterFailure();
	void speechSettingsPanelReachesReadyWithFakeWorker();

private:
	QTemporaryDir m_settingsDirectory;
};
