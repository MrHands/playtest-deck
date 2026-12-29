#pragma once

#include <QCapturableWindow>
#include <QImage>
#include <QMetaType>
#include <QPointer>
#include <QRect>
#include <QScreen>
#include <QString>
#include <QVector>
#include <optional>

#include "projectstore.hpp"

namespace deck
{
	enum class CaptureSourceKind
	{
		Screen,
		Window,
		NativeWindow,
		NativeDisplay
	};

	QString captureSourceKindName(CaptureSourceKind kind);
	std::optional<CaptureSourceKind> captureSourceKindFromName(const QString& name);

	struct CaptureSourceOption
	{
		CaptureSourceKind m_kind = CaptureSourceKind::Screen;
		QString m_label;
		QString m_hint;
		QPointer<QScreen> m_screen;
		QCapturableWindow m_window;
		quintptr m_nativeId = 0;
		qreal m_scale = 1.0;
	};

	QVector<CaptureSourceOption> enumerateCaptureSources();
	std::optional<CaptureSourceOption>
	resolveCaptureSource(const QString& kind, const QString& hint);
	std::optional<CaptureSourceOption> resolveCaptureSource(const CaptureBoundaryConfig& config);

	class CaptureBoundary
	{
	public:
		CaptureBoundary() = default;
		static std::optional<CaptureBoundary> fromConfig(const CaptureBoundaryConfig& config);
		static std::optional<CaptureBoundary> fromSource(
			const CaptureSourceOption& source, QSize pixelSize, QRect rectangle, bool fullWindow
		);
		CaptureBoundaryConfig toConfig() const;
		bool isValid() const;
		QString error() const;
		QString sourceKind() const;
		QString sourceHint() const;
		QSize pixelSize() const;
		double scale() const;
		QRect rectangle() const;
		bool isFullWindow() const;
		bool resolveFrame(const QImage& frame, QImage& cropped, QString& error) const;
		static QRect sourceRelativeRect(const QRect& globalRect, const QRect& sourceGeometry);

	private:
		CaptureBoundaryConfig m_config;
		mutable QString m_error;
	};
} // namespace deck

Q_DECLARE_METATYPE(deck::CaptureBoundaryConfig)
Q_DECLARE_METATYPE(deck::CaptureSourceOption)
