#pragma once

#include <QImage>
#include <QtGlobal>

namespace deck
{
	struct FrozenFrame
	{
		QImage m_image;
		qint64 m_receivedMs = 0;
		qint64 m_sourceTimeUs = -1;
		quint64 m_sequence = 0;
	};
} // namespace deck
