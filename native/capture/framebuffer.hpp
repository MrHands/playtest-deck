#pragma once

#include <QImage>
#include <QString>
#include <optional>

namespace deck
{
	struct FrozenFrame
	{
		QImage m_image;
		qint64 m_receivedMs = 0;
		qint64 m_sourceTimeUs = -1;
		quint64 m_sequence = 0;
	};

	// Times are injected monotonic milliseconds. No media or geometry is inferred.
	class FrameBuffer
	{
	public:
		bool push(QImage image, qint64 receivedMs, qint64 sourceTimeUs = -1);
		void clear();
		std::optional<FrozenFrame>
		freeze(QRect pixels, qint64 nowMs, qint64 maxAgeMs, QString& error) const;
		quint64 sequence() const
		{
			return m_sequence;
		}

	private:
		std::optional<FrozenFrame> m_latest;
		quint64 m_sequence = 0;
	};
	QImage cropPixels(const QImage& source, QRect pixels, QString& error);
} // namespace deck
