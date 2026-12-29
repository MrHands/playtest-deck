#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>

#include "stroke.hpp"

namespace deck
{
	QJsonObject Stroke::toJson() const
	{
		QJsonObject object;
		object.insert(QStringLiteral("color"), m_color.name(QColor::HexArgb));
		object.insert(QStringLiteral("width"), m_width);
		QJsonArray points;
		for (const QPointF& point : m_points)
		{
			QJsonArray pair;
			pair.append(point.x());
			pair.append(point.y());
			points.append(pair);
		}
		object.insert(QStringLiteral("points"), points);
		return object;
	}

	Stroke Stroke::fromJson(const QJsonObject& object)
	{
		Stroke stroke;
		const QString colorName = object.value(QLatin1String("color")).toString();
		const QColor color(colorName);
		if (color.isValid())
		{
			stroke.m_color = color;
		}
		stroke.m_width = object.value(QLatin1String("width")).toDouble(4.0);
		for (const auto& item : object.value(QLatin1String("points")).toArray())
		{
			const QJsonArray pair = item.toArray();
			if (pair.size() >= 2)
			{
				stroke.m_points.append(QPointF(pair.at(0).toDouble(), pair.at(1).toDouble()));
			}
		}
		return stroke;
	}

	QJsonArray strokesToJson(const QVector<Stroke>& strokes)
	{
		QJsonArray array;
		for (const auto& stroke : strokes)
		{
			array.append(stroke.toJson());
		}
		return array;
	}

	QVector<Stroke> strokesFromJson(const QJsonArray& array)
	{
		QVector<Stroke> strokes;
		for (const auto& item : array)
		{
			if (item.isObject())
			{
				strokes.append(Stroke::fromJson(item.toObject()));
			}
		}
		return strokes;
	}

	QByteArray strokesDocumentToJson(const QVector<Stroke>& strokes)
	{
		QJsonObject object;
		object.insert(QStringLiteral("version"), 1);
		object.insert(QStringLiteral("strokes"), strokesToJson(strokes));
		return QJsonDocument(object).toJson(QJsonDocument::Indented);
	}

	QVector<Stroke> strokesDocumentFromJson(const QByteArray& bytes, QString* error)
	{
		QJsonParseError parseError;
		const QJsonDocument document = QJsonDocument::fromJson(bytes, &parseError);
		if (parseError.error != QJsonParseError::NoError || !document.isObject())
		{
			if (error)
			{
				*error = QStringLiteral("Invalid strokes sidecar");
			}
			return {};
		}
		const QJsonObject object = document.object();
		if (object.value(QLatin1String("version")).toInt() != 1 ||
			!object.value(QLatin1String("strokes")).isArray())
		{
			if (error)
			{
				*error = QStringLiteral("Unsupported strokes sidecar");
			}
			return {};
		}
		return strokesFromJson(object.value(QLatin1String("strokes")).toArray());
	}
} // namespace deck
