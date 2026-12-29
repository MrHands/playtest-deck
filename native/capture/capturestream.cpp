#include <QVideoFrame>
#include <QtConcurrentRun>

#include "capturestream.hpp"
#include "pattern.hpp"

namespace deck
{
	CaptureStream::CaptureStream(QObject* parent) : QObject(parent)
	{
		connect(
			&m_screen,
			&QScreenCapture::errorOccurred,
			this,
			[this](QScreenCapture::Error, const QString& error)
			{
				stop();
				emit failed(error);
			}
		);
		connect(
			&m_window,
			&QWindowCapture::errorOccurred,
			this,
			[this](QWindowCapture::Error, const QString& error)
			{
				stop();
				emit failed(error);
			}
		);
		connect(
			&m_conversion,
			&QFutureWatcher<QImage>::finished,
			this,
			[this]
			{
				m_conversionBusy = false;
				if (m_conversionGeneration != m_generation)
				{
					return;
				}
				const auto image = m_conversion.result();
				if (image.isNull())
				{
					stop();
					emit failed(QStringLiteral("Frame conversion failed; no capture saved."));
				}
				else
				{
					emit frameReady(image, m_sourceTimeUs);
				}
			}
		);
		m_synthetic.setInterval(50);
		connect(
			&m_synthetic,
			&QTimer::timeout,
			this,
			[this]
			{
				++m_syntheticFrame;
				emit frameReady(testPattern(m_syntheticFrame), qint64(m_syntheticFrame) * 50000);
			}
		);
#ifdef Q_OS_WIN
		connect(&m_native, &WindowsCapture::frameReady, this, &CaptureStream::frameReady);
		connect(&m_native, &WindowsCapture::failed, this, &CaptureStream::failed);
#endif
	}

	CaptureStream::~CaptureStream()
	{
		stop();
		m_conversion.waitForFinished();
	}

	void CaptureStream::attachSink()
	{
		m_session.setVideoSink(nullptr);
		m_sink = std::make_unique<QVideoSink>();
		const auto generation = m_generation.load();
		connect(
			m_sink.get(),
			&QVideoSink::videoFrameChanged,
			this,
			[this, generation](const QVideoFrame& frame)
			{
				if (generation != m_generation.load() || !frame.isValid() ||
					m_deliveryQueued.exchange(true))
				{
					return;
				}
				// Bound queued video deliveries even if the UI is temporarily busy.
				QMetaObject::invokeMethod(
					this,
					[this, generation, frame]
					{
						m_deliveryQueued = false;
						if (generation != m_generation.load() || m_conversionBusy)
						{
							return;
						}
						m_conversionBusy = true;
						m_conversionGeneration = generation;
						m_sourceTimeUs = frame.startTime();
						m_conversion.setFuture(QtConcurrent::run(
							[frame]
							{
								return frame.toImage();
							}
						));
					},
					Qt::QueuedConnection
				);
			},
			Qt::DirectConnection
		);
		m_session.setVideoSink(m_sink.get());
	}

	void CaptureStream::stop()
	{
		++m_generation;
		m_synthetic.stop();
		m_screen.stop();
		m_window.stop();
		m_session.setScreenCapture(nullptr);
		m_session.setWindowCapture(nullptr);
		m_session.setVideoSink(nullptr);
		m_sink.reset();
#ifdef Q_OS_WIN
		m_native.stop();
#endif
	}

	void CaptureStream::startScreen(QScreen* screen)
	{
		stop();
		if (!screen)
		{
			emit failed(QStringLiteral("Display was removed. Reselect a source."));
			return;
		}
		m_screen.setScreen(screen);
		attachSink();
		m_session.setScreenCapture(&m_screen);
		m_screen.start();
	}

	void CaptureStream::startWindow(QCapturableWindow window)
	{
		stop();
		if (!window.isValid())
		{
			emit failed(QStringLiteral("Window was closed. Reselect a source."));
			return;
		}
		m_window.setWindow(window);
		attachSink();
		m_session.setWindowCapture(&m_window);
		m_window.start();
	}

	void CaptureStream::startSynthetic()
	{
		stop();
		m_synthetic.start();
	}

	void CaptureStream::startNative(quintptr id, bool display)
	{
		stop();
#ifdef Q_OS_WIN
		if (display)
		{
			m_native.startDisplay(id);
		}
		else
		{
			m_native.startWindow(id);
		}
#else
		Q_UNUSED(id);
		Q_UNUSED(display);
		emit failed(QStringLiteral("Windows Graphics Capture is unavailable on this platform."));
#endif
	}
} // namespace deck
