#pragma once

#include <QObject>

class DrawingTest : public QObject
{
	Q_OBJECT
private slots:
	void rendererDotsLinesClippingAndSerialization();
	void rendererPreservesWidthWhenPreviewIsScaled();
	void canvasMapsPreviewToSourcePixelsAndUndoRedoWorks();
	void imageEditorDialogReturnsStrokesAndRenderedImage();
};
