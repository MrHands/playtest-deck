#pragma once

#include <QImage>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QTransform>
#include <QVector>

#include "stroke.hpp"

class QPainter;

namespace deck
{
	class StrokeRenderer
	{
	public:
		static void render(
			QPainter& painter,
			const QVector<Stroke>& strokes,
			const QSize& imageSize,
			const QTransform& imageToTarget = {}
		);
		static QImage renderImage(const QImage& base, const QVector<Stroke>& strokes);
		static QPointF clampPoint(const QPointF& point, const QSize& imageSize);
		static bool pointInsideImage(const QPointF& point, const QSize& imageSize);
	};
} // namespace deck
