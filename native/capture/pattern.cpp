#include <QPainter>

#include "pattern.hpp"

namespace deck
{
	QImage testPattern(quint32 frame, QSize size)
	{
		if (size.width() < 128 || size.height() < 96)
		{
			return {};
		}
		QImage image(size, QImage::Format_RGB32);
		image.fill(QColor(24, 28, 36));
		QPainter painter(&image);
		painter.fillRect(0, 0, 32, 32, Qt::red);
		painter.fillRect(size.width() - 32, 0, 32, 32, Qt::green);
		painter.fillRect(0, size.height() - 32, 32, 32, Qt::blue);
		painter.fillRect(size.width() - 32, size.height() - 32, 32, 32, Qt::yellow);
		// Machine-readable counter and moving bar do not depend on font rendering.
		for (int bit = 0; bit < 32; ++bit)
		{
			painter.fillRect(32 + bit * 8, 48, 8, 16, frame & (1u << bit) ? Qt::white : Qt::black);
		}
		painter.fillRect(
			32 + int(frame % quint32(size.width() - 80)), 96, 16, size.height() - 144, Qt::cyan
		);
		painter.setPen(Qt::white);
		painter.drawText(
			QRect(32, 64, size.width() - 64, 32),
			Qt::AlignCenter,
			QStringLiteral("Playtest Deck target | frame %1").arg(frame)
		);
		return image;
	}
} // namespace deck
