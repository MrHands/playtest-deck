#include <QGuiApplication>
#include <QScreen>
#include <QStringList>
#include <QWindowCapture>

#include "captureboundary.hpp"
#include "framebuffer.hpp"

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace deck
{
	namespace
	{
		QString windowDescription(const QCapturableWindow& window)
		{
			return window.isValid() ? window.description() : QString();
		}
	} // namespace

	QString captureSourceKindName(CaptureSourceKind kind)
	{
		switch (kind)
		{
		case CaptureSourceKind::Screen:
			return QStringLiteral("screen");
		case CaptureSourceKind::Window:
			return QStringLiteral("window");
		case CaptureSourceKind::NativeWindow:
			return QStringLiteral("native-window");
		case CaptureSourceKind::NativeDisplay:
			return QStringLiteral("native-display");
		}
		return QStringLiteral("screen");
	}

	std::optional<CaptureSourceKind> captureSourceKindFromName(const QString& name)
	{
		if (name == QStringLiteral("screen"))
		{
			return CaptureSourceKind::Screen;
		}
		if (name == QStringLiteral("window"))
		{
			return CaptureSourceKind::Window;
		}
		if (name == QStringLiteral("native-window"))
		{
			return CaptureSourceKind::NativeWindow;
		}
		if (name == QStringLiteral("native-display"))
		{
			return CaptureSourceKind::NativeDisplay;
		}
		return std::nullopt;
	}

	QVector<CaptureSourceOption> enumerateCaptureSources()
	{
		QVector<CaptureSourceOption> sources;
#ifdef Q_OS_WIN
		EnumWindows(
			[](HWND handle, LPARAM context) -> BOOL
			{
				if (!IsWindowVisible(handle) || GetWindowTextLengthW(handle) == 0)
				{
					return TRUE;
				}
				wchar_t title[1024]{};
				GetWindowTextW(handle, title, 1024);
				const QString text = QString::fromWCharArray(title).trimmed();
				if (text.isEmpty())
				{
					return TRUE;
				}
				CaptureSourceOption option;
				option.m_kind = CaptureSourceKind::NativeWindow;
				option.m_label = QStringLiteral("Window: ") + text;
				option.m_hint = text;
				option.m_nativeId = reinterpret_cast<quintptr>(handle);
				option.m_scale = 1.0;
				reinterpret_cast<QVector<CaptureSourceOption>*>(context)->append(option);
				return TRUE;
			},
			reinterpret_cast<LPARAM>(&sources)
		);
		const qreal scale = QGuiApplication::primaryScreen()
			? QGuiApplication::primaryScreen()->devicePixelRatio()
			: 1.0;
		for (auto& source : sources)
		{
			source.m_scale = scale;
		}
		EnumDisplayMonitors(
			nullptr,
			nullptr,
			[](HMONITOR monitor, HDC, LPRECT, LPARAM context) -> BOOL
			{
				MONITORINFOEXW info{};
				info.cbSize = sizeof(info);
				if (!GetMonitorInfoW(monitor, &info))
				{
					return TRUE;
				}
				CaptureSourceOption option;
				option.m_kind = CaptureSourceKind::NativeDisplay;
				option.m_label =
					QStringLiteral("Display: ") + QString::fromWCharArray(info.szDevice);
				option.m_hint = QString::fromWCharArray(info.szDevice);
				option.m_nativeId = reinterpret_cast<quintptr>(monitor);
				option.m_scale = 1.0;
				reinterpret_cast<QVector<CaptureSourceOption>*>(context)->append(option);
				return TRUE;
			},
			reinterpret_cast<LPARAM>(&sources)
		);
		for (auto& source : sources)
		{
			if (source.m_kind == CaptureSourceKind::NativeDisplay)
			{
				source.m_scale = scale;
			}
		}
#else
		if (QGuiApplication::platformName().startsWith(QStringLiteral("wayland")))
		{
			// Wayland portal integration remains gated by G2; no production source is advertised.
			return sources;
		}
		for (QScreen* screen : QGuiApplication::screens())
		{
			CaptureSourceOption option;
			option.m_kind = CaptureSourceKind::Screen;
			option.m_label = QStringLiteral("Display: ") + screen->name();
			option.m_hint = screen->name();
			option.m_screen = screen;
			option.m_scale = screen->devicePixelRatio();
			sources.append(option);
		}
		for (const auto& window : QWindowCapture::capturableWindows())
		{
			if (!window.isValid() || windowDescription(window).isEmpty())
			{
				continue;
			}
			CaptureSourceOption option;
			option.m_kind = CaptureSourceKind::Window;
			option.m_label = QStringLiteral("Window: ") + window.description();
			option.m_hint = window.description();
			option.m_window = window;
			option.m_scale = QGuiApplication::primaryScreen()
				? QGuiApplication::primaryScreen()->devicePixelRatio()
				: 1.0;
			sources.append(option);
		}
#endif
		return sources;
	}

	std::optional<CaptureSourceOption>
	resolveCaptureSource(const QString& kind, const QString& hint)
	{
		const auto parsed = captureSourceKindFromName(kind);
		if (!parsed || hint.isEmpty())
		{
			return std::nullopt;
		}
		std::optional<CaptureSourceOption> match;
		for (const auto& source : enumerateCaptureSources())
		{
			if (source.m_kind != *parsed || source.m_hint != hint)
			{
				continue;
			}
			if (match)
			{
				// Ambiguous identity must require reselection.
				return std::nullopt;
			}
			match = source;
		}
		return match;
	}

	std::optional<CaptureSourceOption> resolveCaptureSource(const CaptureBoundaryConfig& config)
	{
		return resolveCaptureSource(config.m_sourceKind, config.m_sourceHint);
	}

	std::optional<CaptureBoundary> CaptureBoundary::fromConfig(const CaptureBoundaryConfig& config)
	{
		if (!config.isValid() || !captureSourceKindFromName(config.m_sourceKind).has_value())
		{
			return std::nullopt;
		}
		CaptureBoundary boundary;
		boundary.m_config = config;
		return boundary;
	}

	std::optional<CaptureBoundary> CaptureBoundary::fromSource(
		const CaptureSourceOption& source, QSize pixelSize, QRect rectangle, bool fullWindow
	)
	{
		if (pixelSize.width() <= 0 || pixelSize.height() <= 0 || source.m_hint.isEmpty())
		{
			return std::nullopt;
		}
		if (fullWindow)
		{
			rectangle = QRect(QPoint(0, 0), pixelSize);
		}
		CaptureBoundaryConfig config;
		config.m_sourceKind = captureSourceKindName(source.m_kind);
		config.m_sourceHint = source.m_hint;
		config.m_pixelWidth = pixelSize.width();
		config.m_pixelHeight = pixelSize.height();
		config.m_scale = source.m_scale > 0 ? source.m_scale : 1.0;
		config.m_rectangle = rectangle;
		config.m_fullWindow = fullWindow;
		return fromConfig(config);
	}

	CaptureBoundaryConfig CaptureBoundary::toConfig() const
	{
		return m_config;
	}

	bool CaptureBoundary::isValid() const
	{
		return m_config.isValid();
	}

	QString CaptureBoundary::error() const
	{
		return m_error;
	}

	QString CaptureBoundary::sourceKind() const
	{
		return m_config.m_sourceKind;
	}

	QString CaptureBoundary::sourceHint() const
	{
		return m_config.m_sourceHint;
	}

	QSize CaptureBoundary::pixelSize() const
	{
		return QSize(m_config.m_pixelWidth, m_config.m_pixelHeight);
	}

	double CaptureBoundary::scale() const
	{
		return m_config.m_scale;
	}

	QRect CaptureBoundary::rectangle() const
	{
		return m_config.m_rectangle;
	}

	bool CaptureBoundary::isFullWindow() const
	{
		return m_config.m_fullWindow;
	}

	bool CaptureBoundary::resolveFrame(const QImage& frame, QImage& cropped, QString& error) const
	{
		cropped = {};
		if (!isValid())
		{
			error = QStringLiteral("Saved capture boundary is invalid. Reselect the source.");
			return false;
		}
		if (frame.isNull())
		{
			error = QStringLiteral("Capture source produced no image.");
			return false;
		}
		const QSize savedSize(m_config.m_pixelWidth, m_config.m_pixelHeight);
		QRect effective = m_config.m_rectangle;
		if (frame.size() != savedSize)
		{
			if (!m_config.m_fullWindow)
			{
				error = QStringLiteral(
					"Source geometry changed. Reselect bounds; no wider capture is substituted."
				);
				return false;
			}
			effective = frame.rect();
		}
		if (effective.isEmpty() || !frame.rect().contains(effective))
		{
			error = QStringLiteral(
				"Capture bounds are outside the selected source. Reselect the source."
			);
			return false;
		}
		cropped = cropPixels(frame, effective, error);
		return !cropped.isNull();
	}

	QRect CaptureBoundary::sourceRelativeRect(const QRect& globalRect, const QRect& sourceGeometry)
	{
		if (!globalRect.isValid() || !sourceGeometry.isValid() ||
			!sourceGeometry.contains(globalRect))
		{
			return {};
		}
		return globalRect.translated(-sourceGeometry.topLeft());
	}
} // namespace deck
