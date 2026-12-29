#pragma once

#include <QImage>
#include <QString>
#include <optional>

#include "frozenframe.hpp"

namespace deck
{
	// Times are injected monotonic milliseconds. No media or geometry is inferred.
	class FrameBuffer
	{
	public:
		bool push(QImage image, qint64 receivedMs, qint64 sourceTimeUs = -1);
		void clear();
		std::optional<FrozenFrame>
		freeze(QRect pixels, qint64 nowMs, qint64 maxAgeMs, QString& error) const;
		quint64 sequence() const;

	private:
		std::optional<FrozenFrame> m_latest;
		quint64 m_sequence = 0;
	};
	QImage cropPixels(const QImage& source, QRect pixels, QString& error);
} // namespace deck
