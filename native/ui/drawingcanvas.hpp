#pragma once

#include <QColor>
#include <QImage>
#include <QPointF>
#include <QRectF>
#include <QVector>
#include <QWidget>

#include "stroke.hpp"

class DrawingCanvas : public QWidget
{
	Q_OBJECT
public:
	explicit DrawingCanvas(const QImage& original, QWidget* parent = nullptr);

	void setOriginalImage(const QImage& original);
	void setStrokes(const QVector<deck::Stroke>& strokes);
	QVector<deck::Stroke> strokes() const;
	void setPenColor(const QColor& color);
	void setPenWidth(qreal width);
	QColor penColor() const;
	qreal penWidth() const;
	bool canUndo() const;
	bool canRedo() const;
	QImage renderedImage() const;
	QImage originalImage() const;
	QRectF imageDisplayRect() const;
	QPointF mapWidgetToImage(const QPointF& widgetPoint) const;

public slots:
	void undo();
	void redo();
	void clearStrokes();

signals:
	void strokesChanged();
	void historyChanged();

protected:
	void paintEvent(QPaintEvent* event) override;
	void mousePressEvent(QMouseEvent* event) override;
	void mouseMoveEvent(QMouseEvent* event) override;
	void mouseReleaseEvent(QMouseEvent* event) override;
	void keyPressEvent(QKeyEvent* event) override;

private:
	void pushUndoState();
	void commitActiveStroke();
	QTransform imageToWidgetTransform() const;

	QImage m_original;
	QVector<deck::Stroke> m_strokes;
	QVector<QVector<deck::Stroke>> m_undoStack;
	QVector<QVector<deck::Stroke>> m_redoStack;
	deck::Stroke m_activeStroke;
	bool m_drawing = false;
	QColor m_penColor = QColor(QStringLiteral("#ff3b6b"));
	qreal m_penWidth = 4.0;
};
