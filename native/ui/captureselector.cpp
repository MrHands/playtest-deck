#include <QCheckBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QVBoxLayout>
#include <cmath>

#include "captureselector.hpp"

namespace
{
	QRectF normalizedRect(const QPointF& first, const QPointF& second)
	{
		return QRectF(first, second).normalized();
	}
} // namespace

class SelectionCanvas : public QWidget
{
public:
	explicit SelectionCanvas(const QImage& image, QWidget* parent = nullptr)
		: QWidget(parent), m_image(image), m_selection(QRect(QPoint(0, 0), image.size()))
	{
		setMinimumSize(480, 320);
		setMouseTracking(true);
		setFocusPolicy(Qt::StrongFocus);
		setCursor(Qt::CrossCursor);
	}

	void setFullWindow(bool full)
	{
		m_fullWindow = full;
		if (full)
		{
			m_selection = m_image.rect();
			m_selection = clampSelection(m_selection);
		}
		update();
	}

	QRect selectedPixels() const
	{
		if (m_fullWindow)
		{
			return m_image.rect();
		}
		return m_selection;
	}

	void setSelectionPixels(const QRect& pixels)
	{
		m_selection = clampSelection(pixels);
		update();
	}

	std::function<void()> m_onSelectionChanged;

protected:
	void paintEvent(QPaintEvent*) override
	{
		QPainter painter(this);
		painter.fillRect(rect(), QColor(QStringLiteral("#14161f")));
		const QRectF display = CaptureSelector::imageDisplayRect(m_image.size(), QRectF(rect()));
		if (!display.isValid())
		{
			return;
		}
		painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
		painter.drawImage(display, m_image);
		const QRectF selection = pixelRectToWidget(selectedPixels());
		if (!m_fullWindow)
		{
			QPainterPath outside;
			outside.addRect(display);
			QPainterPath inner;
			inner.addRect(selection);
			painter.fillPath(outside.subtracted(inner), QColor(0, 0, 0, 120));
			painter.setPen(QPen(QColor(QStringLiteral("#69d9ff")), 2));
			painter.setBrush(Qt::NoBrush);
			painter.drawRect(selection);
			painter.setBrush(QColor(QStringLiteral("#ffffff")));
			painter.setPen(QPen(QColor(QStringLiteral("#20222e")), 1));
			for (const QPointF& corner :
				 {selection.topLeft(),
				  selection.topRight(),
				  selection.bottomLeft(),
				  selection.bottomRight()})
			{
				painter.drawRect(QRectF(corner.x() - 4, corner.y() - 4, 8, 8));
			}
		}
		else
		{
			painter.setPen(QPen(QColor(QStringLiteral("#baff68")), 3));
			painter.setBrush(Qt::NoBrush);
			painter.drawRect(display.adjusted(1, 1, -1, -1));
		}
	}

	void mousePressEvent(QMouseEvent* event) override
	{
		if (m_fullWindow || event->button() != Qt::LeftButton)
		{
			return;
		}
		m_dragStart = event->position();
		const QRectF selection = pixelRectToWidget(selectedPixels());
		const QPointF local = event->position();
		const qreal margin = 10;
		m_mode = DragMode::New;
		if (local.x() >= selection.left() - margin && local.x() <= selection.left() + margin &&
			local.y() >= selection.top() - margin && local.y() <= selection.top() + margin)
		{
			m_mode = DragMode::TopLeft;
		}
		else if (local.x() >= selection.right() - margin &&
				 local.x() <= selection.right() + margin && local.y() >= selection.top() - margin &&
				 local.y() <= selection.top() + margin)
		{
			m_mode = DragMode::TopRight;
		}
		else if (local.x() >= selection.left() - margin && local.x() <= selection.left() + margin &&
				 local.y() >= selection.bottom() - margin &&
				 local.y() <= selection.bottom() + margin)
		{
			m_mode = DragMode::BottomLeft;
		}
		else if (local.x() >= selection.right() - margin &&
				 local.x() <= selection.right() + margin &&
				 local.y() >= selection.bottom() - margin &&
				 local.y() <= selection.bottom() + margin)
		{
			m_mode = DragMode::BottomRight;
		}
		else if (selection.contains(local))
		{
			m_mode = DragMode::Move;
			m_moveOffset = local - selection.topLeft();
		}
		m_originalSelection = selection;
		if (m_mode == DragMode::New)
		{
			m_selection = clampSelection(pixelAt(local));
			update();
			if (m_onSelectionChanged)
			{
				m_onSelectionChanged();
			}
		}
	}

	void mouseMoveEvent(QMouseEvent* event) override
	{
		if (m_fullWindow || !(event->buttons() & Qt::LeftButton))
		{
			return;
		}
		const QRectF display = CaptureSelector::imageDisplayRect(m_image.size(), QRectF(rect()));
		if (!display.isValid())
		{
			return;
		}
		if (m_mode == DragMode::Move)
		{
			const QPointF topLeft = event->position() - m_moveOffset;
			m_selection = clampSelection(widgetRectToPixels(normalizedRect(
				topLeft,
				topLeft +
					QPointF(m_originalSelection.size().width(), m_originalSelection.size().height())
			)));
		}
		else if (m_mode == DragMode::New)
		{
			m_selection =
				clampSelection(widgetRectToPixels(normalizedRect(m_dragStart, event->position())));
		}
		else
		{
			QRectF rect = m_originalSelection;
			const QPointF local = event->position();
			switch (m_mode)
			{
			case DragMode::TopLeft:
				rect.setTopLeft(local);
				break;
			case DragMode::TopRight:
				rect.setTopRight(local);
				break;
			case DragMode::BottomLeft:
				rect.setBottomLeft(local);
				break;
			case DragMode::BottomRight:
				rect.setBottomRight(local);
				break;
			default:
				break;
			}
			m_selection = clampSelection(widgetRectToPixels(rect.normalized()));
		}
		update();
		if (m_onSelectionChanged)
		{
			m_onSelectionChanged();
		}
	}

	void mouseReleaseEvent(QMouseEvent* event) override
	{
		if (event->button() == Qt::LeftButton)
		{
			m_mode = DragMode::None;
		}
	}

private:
	enum class DragMode
	{
		None,
		New,
		Move,
		TopLeft,
		TopRight,
		BottomLeft,
		BottomRight
	};

	QRectF pixelRectToWidget(const QRect& pixels) const
	{
		const QRectF display = CaptureSelector::imageDisplayRect(m_image.size(), QRectF(rect()));
		if (!display.isValid() || m_image.width() <= 0 || m_image.height() <= 0)
		{
			return {};
		}
		const qreal scaleX = display.width() / m_image.width();
		const qreal scaleY = display.height() / m_image.height();
		return QRectF(
			display.left() + pixels.left() * scaleX,
			display.top() + pixels.top() * scaleY,
			pixels.width() * scaleX,
			pixels.height() * scaleY
		);
	}

	QRect widgetRectToPixels(const QRectF& rect) const
	{
		const QRectF imageDisplay =
			CaptureSelector::imageDisplayRect(m_image.size(), QRectF(this->rect()));
		return CaptureSelector::mapLogicalRectToPixels(rect, imageDisplay, m_image.size());
	}

	QRect pixelAt(const QPointF& point) const
	{
		return widgetRectToPixels(QRectF(point, QSizeF(1, 1)));
	}

	QRect clampSelection(const QRect& pixels) const
	{
		return CaptureSelector::clampToImage(pixels, m_image.size());
	}

	QImage m_image;
	QRect m_selection;
	QRectF m_originalSelection;
	QPointF m_dragStart;
	QPointF m_moveOffset;
	DragMode m_mode = DragMode::None;
	bool m_fullWindow = false;
};

CaptureSelector::CaptureSelector(const QImage& frozenFrame, bool allowFullWindow, QWidget* parent)
	: QDialog(parent), m_frozenFrame(frozenFrame)
{
	setWindowTitle(QStringLiteral("Select capture rectangle"));
	setModal(true);
	resize(880, 640);
	auto* layout = new QVBoxLayout(this);
	auto* notice = new QLabel(QStringLiteral(
		"Frozen frame — not live. The capture is restricted to source pixels inside this single "
		"source."
	));
	notice->setWordWrap(true);
	layout->addWidget(notice);
	m_canvas = new SelectionCanvas(frozenFrame, this);
	layout->addWidget(m_canvas, 1);
	auto* footer = new QHBoxLayout;
	m_readout = new QLabel;
	footer->addWidget(m_readout);
	footer->addStretch(1);
	m_fullWindow = new QCheckBox(QStringLiteral("Follow full window / source"));
	m_fullWindow->setEnabled(allowFullWindow);
	footer->addWidget(m_fullWindow);
	layout->addLayout(footer);
	auto* buttons = new QDialogButtonBox;
	auto* confirm =
		buttons->addButton(QStringLiteral("Use selection"), QDialogButtonBox::AcceptRole);
	auto* cancel = buttons->addButton(QDialogButtonBox::Cancel);
	confirm->setDefault(true);
	layout->addWidget(buttons);
	m_canvas->m_onSelectionChanged = [this]()
	{
		updateReadout();
	};
	connect(
		m_fullWindow,
		&QCheckBox::toggled,
		this,
		[this](bool checked)
		{
			m_canvas->setFullWindow(checked);
			m_canvas->setEnabled(!checked);
			updateReadout();
		}
	);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
	updateReadout();
}

void CaptureSelector::setInitialSelection(const QRect& pixels, bool fullWindow)
{
	if (fullWindow && m_fullWindow->isEnabled())
	{
		m_fullWindow->setChecked(true);
		m_canvas->setFullWindow(true);
		m_canvas->setEnabled(false);
	}
	else if (pixels.isValid() && !pixels.isEmpty())
	{
		m_canvas->setSelectionPixels(pixels);
	}
	updateReadout();
}

QRect CaptureSelector::selectedPixels() const
{
	return m_canvas->selectedPixels();
}

bool CaptureSelector::fullWindowSelected() const
{
	return m_fullWindow->isChecked();
}

void CaptureSelector::updateReadout()
{
	const QRect selection = m_canvas->selectedPixels();
	m_readout->setText(QStringLiteral("%1 × %2 source pixels  ·  source %3 × %4")
						   .arg(selection.width())
						   .arg(selection.height())
						   .arg(m_frozenFrame.width())
						   .arg(m_frozenFrame.height()));
}

QRectF CaptureSelector::imageDisplayRect(const QSize& imagePixels, const QRectF& widgetRect)
{
	if (imagePixels.width() <= 0 || imagePixels.height() <= 0 || !widgetRect.isValid())
	{
		return {};
	}
	const qreal scale =
		qMin(widgetRect.width() / imagePixels.width(), widgetRect.height() / imagePixels.height());
	if (scale <= 0)
	{
		return {};
	}
	const QSizeF fitted(imagePixels.width() * scale, imagePixels.height() * scale);
	return QRectF(
		widgetRect.left() + (widgetRect.width() - fitted.width()) / 2.0,
		widgetRect.top() + (widgetRect.height() - fitted.height()) / 2.0,
		fitted.width(),
		fitted.height()
	);
}

QRect CaptureSelector::mapLogicalRectToPixels(
	const QRectF& logicalRect, const QRectF& displayRect, const QSize& imagePixels
)
{
	if (!displayRect.isValid() || displayRect.width() <= 0 || displayRect.height() <= 0 ||
		imagePixels.width() <= 0 || imagePixels.height() <= 0)
	{
		return {};
	}
	const QRectF clamped = logicalRect.normalized().intersected(displayRect);
	if (clamped.width() <= 0 || clamped.height() <= 0)
	{
		return {};
	}
	const qreal scaleX = imagePixels.width() / displayRect.width();
	const qreal scaleY = imagePixels.height() / displayRect.height();
	int left = qRound((clamped.left() - displayRect.left()) * scaleX);
	int top = qRound((clamped.top() - displayRect.top()) * scaleY);
	int right = qRound((clamped.right() - displayRect.left()) * scaleX);
	int bottom = qRound((clamped.bottom() - displayRect.top()) * scaleY);
	left = qBound(0, left, imagePixels.width() - 1);
	top = qBound(0, top, imagePixels.height() - 1);
	right = qBound(left + 1, right, imagePixels.width());
	bottom = qBound(top + 1, bottom, imagePixels.height());
	return QRect(left, top, right - left, bottom - top);
}

QRect CaptureSelector::clampToImage(const QRect& pixels, const QSize& imagePixels)
{
	if (!pixels.isValid() || pixels.isEmpty() || imagePixels.width() <= 0 ||
		imagePixels.height() <= 0)
	{
		return {};
	}
	const QRect imageRect(QPoint(0, 0), imagePixels);
	return pixels.intersected(imageRect);
}
