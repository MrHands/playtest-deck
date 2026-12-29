#include <QKeyEvent>
#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QTransform>

#include "drawingcanvas.hpp"
#include "strokerenderer.hpp"

DrawingCanvas::DrawingCanvas(const QImage& original, QWidget* parent)
	: QWidget(parent), m_original(original)
{
	setMinimumSize(320, 240);
	setFocusPolicy(Qt::StrongFocus);
	setMouseTracking(true);
}

void DrawingCanvas::setOriginalImage(const QImage& original)
{
	m_original = original;
	m_strokes.clear();
	m_undoStack.clear();
	m_redoStack.clear();
	m_drawing = false;
	m_activeStroke = deck::Stroke{};
	update();
	emit historyChanged();
	emit strokesChanged();
}

void DrawingCanvas::setStrokes(const QVector<deck::Stroke>& strokes)
{
	m_strokes = strokes;
	m_undoStack.clear();
	m_redoStack.clear();
	m_drawing = false;
	m_activeStroke = deck::Stroke{};
	update();
	emit historyChanged();
	emit strokesChanged();
}

QVector<deck::Stroke> DrawingCanvas::strokes() const
{
	return m_strokes;
}

void DrawingCanvas::setPenColor(const QColor& color)
{
	if (color.isValid())
	{
		m_penColor = color;
	}
}

void DrawingCanvas::setPenWidth(qreal width)
{
	if (width > 0)
	{
		m_penWidth = width;
	}
}

QColor DrawingCanvas::penColor() const
{
	return m_penColor;
}

qreal DrawingCanvas::penWidth() const
{
	return m_penWidth;
}

bool DrawingCanvas::canUndo() const
{
	return !m_undoStack.isEmpty() || m_drawing;
}

bool DrawingCanvas::canRedo() const
{
	return !m_redoStack.isEmpty();
}

QImage DrawingCanvas::renderedImage() const
{
	return deck::StrokeRenderer::renderImage(m_original, m_strokes);
}

QImage DrawingCanvas::originalImage() const
{
	return m_original;
}

QRectF DrawingCanvas::imageDisplayRect() const
{
	if (m_original.isNull() || m_original.width() <= 0 || m_original.height() <= 0)
	{
		return {};
	}
	const qreal scale = qMin(
		width() / static_cast<qreal>(m_original.width()),
		height() / static_cast<qreal>(m_original.height())
	);
	if (scale <= 0)
	{
		return {};
	}
	const QSizeF fitted(m_original.width() * scale, m_original.height() * scale);
	return QRectF(
		(width() - fitted.width()) / 2.0,
		(height() - fitted.height()) / 2.0,
		fitted.width(),
		fitted.height()
	);
}

QTransform DrawingCanvas::imageToWidgetTransform() const
{
	const QRectF display = imageDisplayRect();
	if (!display.isValid() || m_original.width() <= 0 || m_original.height() <= 0)
	{
		return {};
	}
	QTransform transform;
	transform.translate(display.left(), display.top());
	transform.scale(display.width() / m_original.width(), display.height() / m_original.height());
	return transform;
}

QPointF DrawingCanvas::mapWidgetToImage(const QPointF& widgetPoint) const
{
	const QRectF display = imageDisplayRect();
	if (!display.isValid() || m_original.width() <= 0 || m_original.height() <= 0)
	{
		return {};
	}
	const qreal x = (widgetPoint.x() - display.left()) * m_original.width() / display.width();
	const qreal y = (widgetPoint.y() - display.top()) * m_original.height() / display.height();
	return deck::StrokeRenderer::clampPoint(QPointF(x, y), m_original.size());
}

void DrawingCanvas::pushUndoState()
{
	m_undoStack.append(m_strokes);
	m_redoStack.clear();
	emit historyChanged();
}

void DrawingCanvas::commitActiveStroke()
{
	if (!m_drawing)
	{
		return;
	}
	m_drawing = false;
	if (!m_activeStroke.m_points.isEmpty())
	{
		pushUndoState();
		m_strokes.append(m_activeStroke);
		emit strokesChanged();
	}
	m_activeStroke = deck::Stroke{};
	update();
}

void DrawingCanvas::undo()
{
	if (m_drawing)
	{
		m_drawing = false;
		m_activeStroke = deck::Stroke{};
	}
	if (m_undoStack.isEmpty())
	{
		return;
	}
	m_redoStack.append(m_strokes);
	m_strokes = m_undoStack.takeLast();
	update();
	emit strokesChanged();
	emit historyChanged();
}

void DrawingCanvas::redo()
{
	if (m_drawing)
	{
		commitActiveStroke();
	}
	if (m_redoStack.isEmpty())
	{
		return;
	}
	m_undoStack.append(m_strokes);
	m_strokes = m_redoStack.takeLast();
	update();
	emit strokesChanged();
	emit historyChanged();
}

void DrawingCanvas::clearStrokes()
{
	if (m_drawing)
	{
		m_drawing = false;
		m_activeStroke = deck::Stroke{};
	}
	if (m_strokes.isEmpty())
	{
		return;
	}
	pushUndoState();
	m_strokes.clear();
	update();
	emit strokesChanged();
	emit historyChanged();
}

void DrawingCanvas::paintEvent(QPaintEvent*)
{
	QPainter painter(this);
	painter.fillRect(rect(), QColor(QStringLiteral("#14161f")));
	const QRectF display = imageDisplayRect();
	if (!display.isValid())
	{
		return;
	}
	painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
	painter.drawImage(display, m_original);
	QVector<deck::Stroke> preview = m_strokes;
	if (m_drawing && !m_activeStroke.m_points.isEmpty())
	{
		preview.append(m_activeStroke);
	}
	deck::StrokeRenderer::render(painter, preview, m_original.size(), imageToWidgetTransform());
}

void DrawingCanvas::mousePressEvent(QMouseEvent* event)
{
	if (event->button() != Qt::LeftButton || m_original.isNull())
	{
		return;
	}
	setFocus(Qt::MouseFocusReason);
	m_drawing = true;
	m_activeStroke = deck::Stroke{};
	m_activeStroke.m_color = m_penColor;
	m_activeStroke.m_width = m_penWidth;
	m_activeStroke.m_points.append(mapWidgetToImage(event->position()));
	update();
}

void DrawingCanvas::mouseMoveEvent(QMouseEvent* event)
{
	if (!m_drawing || !(event->buttons() & Qt::LeftButton))
	{
		return;
	}
	const QPointF point = mapWidgetToImage(event->position());
	if (m_activeStroke.m_points.isEmpty() ||
		QLineF(m_activeStroke.m_points.constLast(), point).length() >= 0.25)
	{
		m_activeStroke.m_points.append(point);
		update();
	}
}

void DrawingCanvas::mouseReleaseEvent(QMouseEvent* event)
{
	if (event->button() != Qt::LeftButton)
	{
		return;
	}
	commitActiveStroke();
}

void DrawingCanvas::keyPressEvent(QKeyEvent* event)
{
	if (event->matches(QKeySequence::Undo) ||
		(event->modifiers() == Qt::ControlModifier && event->key() == Qt::Key_Z))
	{
		undo();
		event->accept();
		return;
	}
	if (event->matches(QKeySequence::Redo) ||
		(event->modifiers() == (Qt::ControlModifier | Qt::ShiftModifier) &&
		 event->key() == Qt::Key_Z) ||
		(event->modifiers() == Qt::ControlModifier && event->key() == Qt::Key_Y))
	{
		redo();
		event->accept();
		return;
	}
	QWidget::keyPressEvent(event);
}
