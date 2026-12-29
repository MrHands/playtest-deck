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
	void shortcutManagerReportsVisibleUnavailabilityAndConflicts();
	void startupManagerKeepsOneMechanismAndSupportsRemoval();
};
