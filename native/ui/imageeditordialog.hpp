#pragma once

#include <QDialog>
#include <QImage>
#include <QVector>

#include "stroke.hpp"

class DrawingCanvas;
class QSpinBox;

class ImageEditorDialog : public QDialog
{
	Q_OBJECT
public:
	explicit ImageEditorDialog(
		const QImage& original,
		const QVector<deck::Stroke>& initialStrokes = {},
		QWidget* parent = nullptr
	);

	QVector<deck::Stroke> strokes() const;
	QImage renderedImage() const;

private:
	DrawingCanvas* m_canvas;
	QSpinBox* m_width;
};
