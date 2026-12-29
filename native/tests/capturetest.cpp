#include <QBuffer>
#include <QtTest>

#include "capture/framebuffer.hpp"
#include "capture/pattern.hpp"

class CaptureTest : public QObject
{
	Q_OBJECT
private slots:
	void cornersAndChangingCounter()
	{
		const auto image = deck::testPattern(1);
		QCOMPARE(image.pixelColor(0, 0), QColor(Qt::red));
		QCOMPARE(image.pixelColor(639, 0), QColor(Qt::green));
		QCOMPARE(image.pixelColor(0, 359), QColor(Qt::blue));
		QCOMPARE(image.pixelColor(639, 359), QColor(Qt::yellow));
		QVERIFY(image != deck::testPattern(2));
	}
	void exactCropAndRoundTrip()
	{
		const auto source = deck::testPattern(17);
		QString error;
		const QRect bounds(27, 21, 309, 173);
		const auto cropped = deck::cropPixels(source, bounds, error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QCOMPARE(cropped.size(), bounds.size());
		for (int y = 0; y < cropped.height(); ++y)
		{
			for (int x = 0; x < cropped.width(); ++x)
			{
				QCOMPARE(cropped.pixel(x, y), source.pixel(x + bounds.x(), y + bounds.y()));
			}
		}
		QByteArray bytes;
		QBuffer output(&bytes);
		QVERIFY(output.open(QIODevice::WriteOnly));
		QVERIFY(cropped.save(&output, "PNG"));
		QCOMPARE(QImage::fromData(bytes, "PNG"), cropped);
	}
	void rejectsUncertainBounds()
	{
		QString error;
		const auto source = deck::testPattern(0);
		for (const QRect rect :
			 {QRect(), QRect(-1, 0, 20, 20), QRect(630, 350, 20, 20), QRect(0, 0, 641, 360)})
		{
			QVERIFY(deck::cropPixels(source, rect, error).isNull());
			QVERIFY(!error.isEmpty());
		}
		QVERIFY(deck::cropPixels({}, QRect(0, 0, 1, 1), error).isNull());
	}
	void sourcePixelCoordinatesIgnoreDisplayScale()
	{
		auto source = deck::testPattern(7);
		source.setDevicePixelRatio(1.5);
		QString error;
		const auto crop = deck::cropPixels(source, QRect(600, 320, 40, 40), error);
		QVERIFY(error.isEmpty());
		QCOMPARE(crop.size(), QSize(40, 40));
		QCOMPARE(crop.devicePixelRatio(), 1.0);
		QCOMPARE(crop.pixel(39, 39), source.pixel(639, 359));
		QCOMPARE(crop.pixelColor(39, 39), QColor(Qt::yellow));
	}
	void bufferFreshnessAndLoss()
	{
		deck::FrameBuffer buffer;
		QString error;
		const QRect rect(0, 0, 20, 20);
		QVERIFY(!buffer.freeze(rect, 0, 250, error));
		QVERIFY(buffer.push(deck::testPattern(1), 100, 1000));
		QVERIFY(buffer.freeze(rect, 350, 250, error));
		QVERIFY(!buffer.freeze(rect, 351, 250, error));
		QVERIFY(!buffer.freeze(rect, 99, 250, error));
		QVERIFY(!buffer.push(deck::testPattern(2), 200, 1000));
		QVERIFY(!buffer.freeze(rect, 200, 250, error));
		QVERIFY(buffer.push(deck::testPattern(3), 201, 1001));
		QVERIFY(!buffer.push(deck::testPattern(4, {800, 600}), 202, 1002));
		QVERIFY(!buffer.freeze(rect, 202, 250, error));
		QVERIFY(buffer.push(deck::testPattern(5), 203, 1003));
		QVERIFY(!buffer.push(deck::testPattern(6), 204, -1));
		QVERIFY(!buffer.freeze(rect, 204, 250, error));
		QVERIFY(buffer.push(deck::testPattern(7), 205, -1));
		QVERIFY(buffer.push(deck::testPattern(8), 206, -1));
		buffer.clear();
		QVERIFY(!buffer.freeze(rect, 203, 250, error));
	}
	void tenSyntheticFramesAreNotDesktopEvidence()
	{
		deck::FrameBuffer buffer;
		QString error;
		QImage previous;
		for (quint32 i = 0; i < 10; ++i)
		{
			QVERIFY(buffer.push(deck::testPattern(i), i * 10, i * 10000));
			auto frozen = buffer.freeze(QRect(32, 48, 256, 16), i * 10, 250, error);
			QVERIFY(frozen.has_value());
			QVERIFY(frozen->m_image != previous);
			previous = frozen->m_image;
			QCOMPARE(frozen->m_sequence, quint64(i + 1));
		}
	}
};
QTEST_MAIN(CaptureTest)
#include "capturetest.moc"
