#pragma once

#include <QObject>

class CliTest : public QObject
{
	Q_OBJECT
private slots:
	void commandLineParsesCommandsAndPreservesAliases();
	void commandLineRejectsMalformedInput();
	void commandRouterRoutesThroughControllerAndServesStatus();
	void launcherGeneratorWritesRelocatableAbsolutePaths();
	void launcherGeneratorIncludesEveryConfiguredProject();
	void cliAndLaunchersWorkFromAnotherDirectoryWithUnicodePaths();
	void shortcutManagerReportsVisibleUnavailabilityAndConflicts();
	void startupManagerKeepsOneMechanismAndSupportsRemoval();
};
