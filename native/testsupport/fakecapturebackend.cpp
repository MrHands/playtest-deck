#include "fakecapturebackend.hpp"
#include "pattern.hpp"

namespace deck
{
	FakeCaptureBackend::FakeCaptureBackend(QObject* parent) : CaptureBackend(parent)
	{
		m_timer.setInterval(50);
		connect(
			&m_timer,
			&QTimer::timeout,
			this,
			[this]
			{
				if (!m_sharing)
				{
					return;
				}
				++m_frame;
				emit frameReady(testPattern(m_frame, m_syntheticSize), qint64(m_frame) * 50000);
			}
		);
	}

	FakeCaptureBackend::~FakeCaptureBackend()
	{
		m_timer.stop();
	}

	void FakeCaptureBackend::begin(const QString& description)
	{
		++m_startCount;
		if (!m_failOnStart.isEmpty())
		{
			m_sharing = false;
			m_description.clear();
			emit failed(m_failOnStart);
			return;
		}
		m_sharing = true;
		m_description = description;
		emit sharingChanged(true, m_description);
	}

	void FakeCaptureBackend::startScreen(QScreen* screen)
	{
		Q_UNUSED(screen);
		begin(QStringLiteral("Fake Qt screen"));
	}

	void FakeCaptureBackend::startWindow(QCapturableWindow window)
	{
		Q_UNUSED(window);
		begin(QStringLiteral("Fake Qt window"));
	}

	void FakeCaptureBackend::startNative(quintptr id, bool display)
	{
		Q_UNUSED(id);
		begin(
			display ? QStringLiteral("Fake native display") : QStringLiteral("Fake native window")
		);
	}

	void FakeCaptureBackend::startSynthetic()
	{
		stop();
		m_customFrame = QImage();
		begin(QStringLiteral("Generated synthetic test pattern"));
		m_timer.start();
	}

	void FakeCaptureBackend::startManual(const QString& description)
	{
		stop();
		m_timer.stop();
		m_customFrame = QImage();
		begin(description);
	}

	void FakeCaptureBackend::stop()
	{
		m_timer.stop();
		const bool wasSharing = m_sharing;
		m_sharing = false;
		m_description.clear();
		if (wasSharing)
		{
			++m_stopCount;
			emit sharingChanged(false, QString());
		}
	}

	bool FakeCaptureBackend::isSharing() const
	{
		return m_sharing;
	}

	QString FakeCaptureBackend::sourceDescription() const
	{
		return m_description;
	}

	void FakeCaptureBackend::emitFrame(const QImage& image, qint64 sourceTimeUs)
	{
		m_customFrame = image;
		++m_frame;
		emit frameReady(image, sourceTimeUs >= 0 ? sourceTimeUs : qint64(m_frame) * 50000);
	}

	void FakeCaptureBackend::fail(const QString& message)
	{
		stop();
		emit failed(message);
	}

	void FakeCaptureBackend::setFailOnStart(const QString& message)
	{
		m_failOnStart = message;
	}

	void FakeCaptureBackend::setSyntheticSize(QSize size)
	{
		if (size.width() > 0 && size.height() > 0)
		{
			m_syntheticSize = size;
		}
	}

	void FakeCaptureBackend::setSyntheticIntervalMs(int milliseconds)
	{
		m_timer.setInterval(qMax(1, milliseconds));
	}

	int FakeCaptureBackend::startCount() const
	{
		return m_startCount;
	}

	int FakeCaptureBackend::stopCount() const
	{
		return m_stopCount;
	}
} // namespace deck
