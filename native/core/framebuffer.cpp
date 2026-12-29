#include "framebuffer.hpp"

namespace deck
{
	QImage cropPixels(const QImage& source, QRect pixels, QString& error)
	{
		error.clear();
		if (source.isNull() || pixels.isEmpty() || !source.rect().contains(pixels))
		{
			error =
				QStringLiteral("Invalid source-pixel rectangle. Reselect; no full-source fallback."
				);
			return {};
		}
		auto image = source.copy(pixels);
		image.setDevicePixelRatio(1);
		return image;
	}

	bool FrameBuffer::push(QImage image, qint64 receivedMs, qint64 sourceTimeUs)
	{
		if (image.isNull())
		{
			clear();
			return false;
		}
		if (m_latest &&
			(m_latest->m_image.size() != image.size() ||
			 (m_latest->m_sourceTimeUs >= 0 && sourceTimeUs <= m_latest->m_sourceTimeUs)))
		{
			clear();
			return false;
		}
		m_latest = FrozenFrame{std::move(image), receivedMs, sourceTimeUs, ++m_sequence};
		return true;
	}

	void FrameBuffer::clear()
	{
		m_latest.reset();
	}

	quint64 FrameBuffer::sequence() const
	{
		return m_sequence;
	}

	std::optional<FrozenFrame>
	FrameBuffer::freeze(QRect pixels, qint64 nowMs, qint64 maxAgeMs, QString& error) const
	{
		error.clear();
		if (!m_latest || nowMs < m_latest->m_receivedMs ||
			nowMs - m_latest->m_receivedMs > maxAgeMs)
		{
			error = QStringLiteral(
				"No fresh frame. Check permission and source visibility, then reselect."
			);
			return std::nullopt;
		}
		auto image = cropPixels(m_latest->m_image, pixels, error);
		if (image.isNull())
		{
			return std::nullopt;
		}
		auto result = *m_latest;
		result.m_image = std::move(image);
		return result;
	}
} // namespace deck
