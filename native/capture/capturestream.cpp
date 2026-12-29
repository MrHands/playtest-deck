#include <QScreen>
#include <QVideoFrame>
#include <QtConcurrentRun>

#include "capturestream.hpp"

namespace deck
{
	CaptureStream::CaptureStream(QObject* parent) : CaptureBackend(parent)
	{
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
		if (m_screen)
		{
			m_screen->stop();
		}
		if (m_window)
		{
			m_window->stop();
		}
		m_session.setScreenCapture(nullptr);
		m_session.setWindowCapture(nullptr);
		m_session.setVideoSink(nullptr);
		m_sink.reset();
#ifdef Q_OS_WIN
		m_native.stop();
#endif
		const bool wasSharing = m_sharing;
		m_sharing = false;
		m_description.clear();
		if (wasSharing)
		{
			emit sharingChanged(false, QString());
		}
	}

	bool CaptureStream::isSharing() const
	{
		return m_sharing;
	}

	QString CaptureStream::sourceDescription() const
	{
		return m_description;
	}

	void CaptureStream::startScreen(QScreen* screen)
	{
		stop();
		if (!screen)
		{
			emit failed(QStringLiteral("Display was removed. Reselect a source."));
			return;
		}
		if (!m_screen)
		{
			m_screen = new QScreenCapture(this);
			connect(
				m_screen,
				&QScreenCapture::errorOccurred,
				this,
				[this](QScreenCapture::Error, const QString& error)
				{
					stop();
					emit failed(error);
				}
			);
		}
		m_description = screen->name();
		m_sharing = true;
		emit sharingChanged(true, m_description);
		m_screen->setScreen(screen);
		attachSink();
		m_session.setScreenCapture(m_screen);
		m_screen->start();
	}

	void CaptureStream::startWindow(QCapturableWindow window)
	{
		stop();
		if (!window.isValid())
		{
			emit failed(QStringLiteral("Window was closed. Reselect a source."));
			return;
		}
		if (!m_window)
		{
			m_window = new QWindowCapture(this);
			connect(
				m_window,
				&QWindowCapture::errorOccurred,
				this,
				[this](QWindowCapture::Error, const QString& error)
				{
					stop();
					emit failed(error);
				}
			);
		}
		m_description = window.description();
		m_sharing = true;
		emit sharingChanged(true, m_description);
		m_window->setWindow(window);
		attachSink();
		m_session.setWindowCapture(m_window);
		m_window->start();
	}

	void CaptureStream::startNative(quintptr id, bool display)
	{
		stop();
#ifdef Q_OS_WIN
		m_description = display ? QStringLiteral("Windows Graphics Capture display")
								: QStringLiteral("Windows Graphics Capture window");
		m_sharing = true;
		emit sharingChanged(true, m_description);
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
