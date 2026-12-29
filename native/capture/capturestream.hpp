#pragma once

#include <QCapturableWindow>
#include <QFutureWatcher>
#include <QImage>
#include <QMediaCaptureSession>
#include <QScreenCapture>
#include <QTimer>
#include <QVideoSink>
#include <QWindowCapture>
#include <atomic>
#include <memory>

#ifdef Q_OS_WIN
#include "platform/windowscapture.hpp"
#endif

namespace deck
{
	class CaptureStream : public QObject
	{
		Q_OBJECT
	public:
		explicit CaptureStream(QObject* parent = nullptr);
		~CaptureStream() override;
		void startScreen(QScreen* screen);
		void startWindow(QCapturableWindow window);
		void startSynthetic();
		void startNative(quintptr id, bool display);
		void stop();
	signals:
		void frameReady(const QImage& image, qint64 sourceTimeUs);
		void failed(const QString& message);

	private:
		void attachSink();
		QMediaCaptureSession m_session;
		QScreenCapture m_screen;
		QWindowCapture m_window;
		std::unique_ptr<QVideoSink> m_sink;
		QFutureWatcher<QImage> m_conversion;
		QTimer m_synthetic;
		quint32 m_syntheticFrame = 0;
		std::atomic<quint64> m_generation{0};
		std::atomic_bool m_deliveryQueued{false};
		quint64 m_conversionGeneration = 0;
		qint64 m_sourceTimeUs = -1;
		bool m_conversionBusy = false;
#ifdef Q_OS_WIN
		WindowsCapture m_native;
#endif
	};
} // namespace deck
