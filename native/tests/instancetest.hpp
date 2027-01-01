#pragma once

#include <QObject>

class InstanceTest : public QObject
{
	Q_OBJECT
private slots:
	void secondLaunchActivatesOwnerWithoutReplacingIt();
	void requestsAreBoundedValidatedAndIdempotent();
	void diagnosticsDialogGeneratesLaunchersForAllProjects();
	void diagnosticsSetupUsesInstalledWorkerLayout();
	void diagnosticsReportsDevelopmentRuntimeAndRecovery();
	void trayFallbackKeepsWindowUsable();
};
