#pragma once

#include <QObject>

class CaptureBoundaryTest : public QObject
{
	Q_OBJECT
private slots:
	void boundaryValidationAndSourcePixelCrop();
	void sourceRelativeCoordinatesHandleNegativeOrigins();
	void fullWindowFollowsGeometryWithoutWideningFixedBounds();
	void captureServiceCropsAndReleasesSharing();
	void captureServicePreservesPressOrderAcrossQueuedRequests();
	void captureServiceRejectsUnavailableSourceAndGeometryChange();
	void captureServiceCancelIgnoresLateCallbacks();
	void captureServiceInteractiveSelectionAndCancellation();
	void captureServiceSourceFailureAndTimeout();
	void captureConfigurationPreselectsAndCommits();
	void captureConfigurationCancelFailureAndMissingSource();
	void captureConfigurationStaleCallbacksAndSerialization();
	void captureFirstShotUsesBoundaryCommitter();
	void selectorMapsLogicalPreviewToSourcePixels();
};
