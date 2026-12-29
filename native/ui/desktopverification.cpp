#include <QApplication>
#include <QColor>
#include <QElapsedTimer>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPalette>
#include <QRect>
#include <QScreen>
#include <QTimer>
#include <QWidget>
#include <QWindowCapture>
#include <cstdio>

#include "capture/capturestream.hpp"
#include "capture/framebuffer.hpp"
#include "desktopverification.hpp"
#include "patternwindow.hpp"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

qint64 nativeFrameAgeUs(qint64 sourceTimeUs)
{
#ifdef Q_OS_WIN
	LARGE_INTEGER counter{};
	LARGE_INTEGER frequency{};
	if (sourceTimeUs >= 0 && QueryPerformanceCounter(&counter) &&
		QueryPerformanceFrequency(&frequency))
	{
		const qint64 nowUs = counter.QuadPart / frequency.QuadPart * 1000000 +
			counter.QuadPart % frequency.QuadPart * 1000000 / frequency.QuadPart;
		return nowUs - sourceTimeUs;
	}
#else
	Q_UNUSED(sourceTimeUs);
#endif
	return -1;
}

int verifyDesktop(QApplication& app, bool native, bool perShot, bool display)
{
#ifndef Q_OS_WIN
	if (native)
	{
		std::fprintf(stderr, "Windows Graphics Capture requires an interactive Windows host.\n");
		return 1;
	}
#endif
	PatternWindow target(true);
	if (app.arguments().contains("--fullscreen-target"))
	{
		target.showFullScreen();
	}
	else
	{
		target.show();
	}
	QWidget cover;
	if (app.arguments().contains("--covered"))
	{
		cover.setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
		cover.setGeometry(target.frameGeometry());
		cover.setAutoFillBackground(true);
		auto palette = cover.palette();
		palette.setColor(QPalette::Window, Qt::magenta);
		cover.setPalette(palette);
		cover.show();
	}
	deck::CaptureStream stream;
	deck::FrameBuffer buffer;
	QElapsedTimer clock;
	clock.start();
	qint64 commandMs = 0;
	QJsonArray frames;
	QImage previous;
	QRect targetPixels;
	QSize displayPixels;
	auto start = [&]
	{
		commandMs = clock.elapsed();
		buffer.clear();
#ifdef Q_OS_WIN
		const auto handle = reinterpret_cast<HWND>(target.winId());
		const auto monitor = MonitorFromWindow(handle, MONITOR_DEFAULTTONULL);
		if (display)
		{
			MONITORINFO info{};
			info.cbSize = sizeof(info);
			RECT bounds{};
			if (!monitor || !GetMonitorInfoW(monitor, &info) || !GetWindowRect(handle, &bounds))
			{
				std::fprintf(stderr, "Cannot establish target geometry on selected display.\n");
				app.exit(1);
				return;
			}
			targetPixels = QRect(
				bounds.left - info.rcMonitor.left,
				bounds.top - info.rcMonitor.top,
				bounds.right - bounds.left,
				bounds.bottom - bounds.top
			);
			displayPixels = QSize(
				info.rcMonitor.right - info.rcMonitor.left,
				info.rcMonitor.bottom - info.rcMonitor.top
			);
		}
		if (native)
		{
			stream.startNative(
				display ? reinterpret_cast<quintptr>(monitor) : quintptr(target.winId()), display
			);
			return;
		}
#else
		Q_UNUSED(native);
#endif
		if (display)
		{
			stream.startScreen(target.screen());
			return;
		}
		for (const auto& window : QWindowCapture::capturableWindows())
		{
			if (window.description() == target.windowTitle())
			{
				stream.startWindow(window);
				return;
			}
		}
		std::fprintf(stderr, "Test target not available through QWindowCapture.\n");
		app.exit(1);
	};
	QObject::connect(
		&stream,
		&deck::CaptureStream::failed,
		&app,
		[&](const QString& message)
		{
			std::fprintf(stderr, "%s\n", qPrintable(message));
			app.exit(1);
		}
	);
	QObject::connect(
		&stream,
		&deck::CaptureStream::frameReady,
		&app,
		[&](const QImage& image, qint64 sourceTimeUs)
		{
			QString error;
			if (display && image.size() != displayPixels)
			{
				std::fprintf(
					stderr, "Display source pixel size does not match monitor geometry.\n"
				);
				app.exit(1);
				return;
			}
			const auto evidence = display ? deck::cropPixels(image, targetPixels, error) : image;
			if (evidence.isNull())
			{
				std::fprintf(stderr, "Target not within one known display source.\n");
				app.exit(1);
				return;
			}
			if (evidence == previous)
			{
				return;
			}
			if (evidence.pixelColor(4, 4) != QColor(Qt::red) ||
				evidence.pixelColor(evidence.width() - 5, 4) != QColor(Qt::green) ||
				evidence.pixelColor(4, evidence.height() - 5) != QColor(Qt::blue) ||
				evidence.pixelColor(evidence.width() - 5, evidence.height() - 5) !=
					QColor(Qt::yellow))
			{
				std::fprintf(
					stderr, "Captured target corners do not match; no desktop support inferred.\n"
				);
				app.exit(1);
				return;
			}
			if (!buffer.push(image, clock.elapsed(), sourceTimeUs))
			{
				std::fprintf(stderr, "Frame buffer rejected source.\n");
				app.exit(1);
				return;
			}
			const QRect rect(
				(display ? targetPixels.x() : 0) + 32,
				(display ? targetPixels.y() : 0) + 48,
				256,
				16
			);
			const auto cropped = buffer.freeze(rect, clock.elapsed(), 250, error);
			if (!cropped)
			{
				std::fprintf(stderr, "%s\n", qPrintable(error));
				app.exit(1);
				return;
			}
			for (int y = 0; y < rect.height(); ++y)
			{
				for (int x = 0; x < rect.width(); ++x)
				{
					if (cropped->m_image.pixel(x, y) != image.pixel(x + rect.x(), y + rect.y()))
					{
						std::fprintf(stderr, "Native-frame crop mismatch.\n");
						app.exit(1);
						return;
					}
				}
			}
			frames.append(QJsonObject{
				{"sourceTimeUs", sourceTimeUs},
				{"sourceAgeUs", native ? nativeFrameAgeUs(sourceTimeUs) : -1},
				{"commandToFrameMs", clock.elapsed() - commandMs},
				{"sourceWidth", image.width()},
				{"sourceHeight", image.height()},
				{"pixelCropVerified", true},
				{"cornersVerified", true}
			});
			previous = evidence;
			if (frames.size() == 10)
			{
				stream.stop();
				std::printf(
					"%s\n",
					QJsonDocument(QJsonObject{
									  {"qtVersion", qVersion()},
									  {"platform", QGuiApplication::platformName()},
									  {"backend", native ? "WGC" : "Qt window"},
									  {"perShot", perShot},
									  {"covered", app.arguments().contains("--covered")},
									  {"fullscreenTarget",
									   app.arguments().contains("--fullscreen-target")},
									  {"display", display},
									  {"targetDpr", target.devicePixelRatioF()},
									  {"frames", frames}
								  })
						.toJson(QJsonDocument::Compact)
						.constData()
				);
				app.exit(0);
			}
			else if (perShot)
			{
				stream.stop();
				QTimer::singleShot(0, &app, start);
			}
			else
			{
				commandMs = clock.elapsed();
			}
		}
	);
	QTimer::singleShot(
		20000,
		&app,
		[&]
		{
			std::fprintf(stderr, "Desktop verification timed out.\n");
			app.exit(1);
		}
	);
	QTimer::singleShot(250, &app, start);
	return app.exec();
}
