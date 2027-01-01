#pragma once

#include <QDialog>
#include <QImage>
#include <QRect>
#include <QRectF>
#include <QSize>

class QCheckBox;
class QLabel;
class SelectionCanvas;

class CaptureSelector : public QDialog
{
	Q_OBJECT
public:
	explicit CaptureSelector(
		const QImage& frozenFrame, bool allowFullWindow = false, QWidget* parent = nullptr
	);

	void setInitialSelection(const QRect& pixels, bool fullWindow = false);
	QRect selectedPixels() const;
	bool fullWindowSelected() const;

	static QRectF imageDisplayRect(const QSize& imagePixels, const QRectF& widgetRect);
	static QRect mapLogicalRectToPixels(
		const QRectF& logicalRect, const QRectF& displayRect, const QSize& imagePixels
	);
	static QRect clampToImage(const QRect& pixels, const QSize& imagePixels);

private:
	void updateReadout();

	QImage m_frozenFrame;
	SelectionCanvas* m_canvas;
	QLabel* m_readout;
	QCheckBox* m_fullWindow;
};
