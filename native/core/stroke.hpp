#pragma once

#include <QColor>
#include <QJsonArray>
#include <QJsonObject>
#include <QPointF>
#include <QVector>

namespace deck
{
	struct Stroke
	{
		QColor m_color = QColor(QStringLiteral("#ff3b6b"));
		qreal m_width = 4.0;
		QVector<QPointF> m_points;

		bool isEmpty() const
		{
			return m_points.isEmpty() || m_width <= 0;
		}
		QJsonObject toJson() const;
		static Stroke fromJson(const QJsonObject& object);
	};

	QJsonArray strokesToJson(const QVector<Stroke>& strokes);
	QVector<Stroke> strokesFromJson(const QJsonArray& array);
	QByteArray strokesDocumentToJson(const QVector<Stroke>& strokes);
	QVector<Stroke> strokesDocumentFromJson(const QByteArray& bytes, QString* error = nullptr);
} // namespace deck
