#pragma once

#include <QCapturableWindow>
#include <QFutureWatcher>
#include <QImage>
#include <QMediaCaptureSession>
#include <QScreenCapture>
#include <QVideoSink>
#include <QWindowCapture>
#include <atomic>
#include <memory>

#include "capturebackend.hpp"

#ifdef Q_OS_WIN
#include "windowscapture.hpp"
#endif

namespace deck
{
	class CaptureStream : public CaptureBackend
	{
		Q_OBJECT
	public:
		explicit CaptureStream(QObject* parent = nullptr);
		~CaptureStream() override;
		void startScreen(QScreen* screen) override;
		void startWindow(QCapturableWindow window) override;
		void startNative(quintptr id, bool display) override;
		void stop() override;
		bool isSharing() const override;
		QString sourceDescription() const override;

	private:
		void attachSink();
		QMediaCaptureSession m_session;
		QScreenCapture* m_screen = nullptr;
		QWindowCapture* m_window = nullptr;
		std::unique_ptr<QVideoSink> m_sink;
		QFutureWatcher<QImage> m_conversion;
		std::atomic<quint64> m_generation{0};
		std::atomic_bool m_deliveryQueued{false};
		quint64 m_conversionGeneration = 0;
		qint64 m_sourceTimeUs = -1;
		bool m_conversionBusy = false;
		bool m_sharing = false;
		QString m_description;
#ifdef Q_OS_WIN
		WindowsCapture m_native;
#endif
	};
} // namespace deck
