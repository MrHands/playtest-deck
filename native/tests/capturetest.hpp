#pragma once

#include <QObject>

class CaptureTest : public QObject
{
	Q_OBJECT
private slots:
	void cornersAndChangingCounter();
	void exactCropAndRoundTrip();
	void rejectsUncertainBounds();
	void sourcePixelCoordinatesIgnoreDisplayScale();
	void bufferFreshnessAndLoss();
	void tenSyntheticFramesAreNotDesktopEvidence();
};
