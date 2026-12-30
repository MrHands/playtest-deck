#pragma once

#include <QObject>

class AudioTest : public QObject
{
	Q_OBJECT
private slots:
	void wavHeaderIsWellFormedAndBounded();
	void workerAdapterRoundTripsOfflineMalformedAndCrashRecovery();
	void workerAdapterReportsMissingExecutable();
	void workerScriptPathResolvesWorkingBundledAndFallbackLocations();
	void speechRuntimeResolutionIgnoresDecoyWorkingDirectories();
	void speechModelManagerInstallsVerifiesImportsAndRejectsDamagedFiles();
	void speechModelManagerReportsNetworkAndCacheFailures();
	void speechSetupControllerRestoresDamagedModel();
	void speechSetupControllerStatesAndProbe();
	void transcriptionQueueSerializesOrdersAndRetries();
};
