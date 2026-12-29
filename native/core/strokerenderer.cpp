#include <QPainter>
#include <QPainterPath>
#include <QPen>

#include "strokerenderer.hpp"

namespace deck
{
	void StrokeRenderer::render(
		QPainter& painter,
		const QVector<Stroke>& strokes,
		const QSize& imageSize,
		const QTransform& imageToTarget
	)
	{
		if (imageSize.width() <= 0 || imageSize.height() <= 0 || strokes.isEmpty())
		{
			return;
		}
		painter.save();
		painter.setRenderHint(QPainter::Antialiasing, true);
		painter.setTransform(imageToTarget, true);
		painter.setClipRect(QRectF(QPointF(0, 0), QSizeF(imageSize)));
		for (const auto& stroke : strokes)
		{
			if (stroke.isEmpty())
			{
				continue;
			}
			QPen pen(stroke.m_color);
			pen.setWidthF(stroke.m_width);
			pen.setCapStyle(Qt::RoundCap);
			pen.setJoinStyle(Qt::RoundJoin);
			pen.setCosmetic(false);
			painter.setPen(pen);
			painter.setBrush(stroke.m_color);
			if (stroke.m_points.size() == 1)
			{
				const qreal radius = qMax<qreal>(0.5, stroke.m_width / 2.0);
				painter.drawEllipse(stroke.m_points.constFirst(), radius, radius);
				continue;
			}
			QPainterPath path;
			path.moveTo(stroke.m_points.constFirst());
			for (int index = 1; index < stroke.m_points.size(); ++index)
			{
				path.lineTo(stroke.m_points.at(index));
			}
			painter.drawPath(path);
		}
		painter.restore();
	}

	QImage StrokeRenderer::renderImage(const QImage& base, const QVector<Stroke>& strokes)
	{
		if (base.isNull())
		{
			return {};
		}
		QImage result = base.convertToFormat(QImage::Format_ARGB32_Premultiplied);
		result.setDevicePixelRatio(1.0);
		QPainter painter(&result);
		render(painter, strokes, result.size());
		painter.end();
		return result;
	}

	QPointF StrokeRenderer::clampPoint(const QPointF& point, const QSize& imageSize)
	{
		if (imageSize.width() <= 0 || imageSize.height() <= 0)
		{
			return {};
		}
		return QPointF(
			qBound<qreal>(0.0, point.x(), imageSize.width() - 1.0),
			qBound<qreal>(0.0, point.y(), imageSize.height() - 1.0)
		);
	}

	bool StrokeRenderer::pointInsideImage(const QPointF& point, const QSize& imageSize)
	{
		return imageSize.width() > 0 && imageSize.height() > 0 && point.x() >= 0 &&
			point.y() >= 0 && point.x() < imageSize.width() && point.y() < imageSize.height();
	}
} // namespace deck
