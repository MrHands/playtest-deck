#include <QJsonDocument>
#include <QJsonObject>
#include <QMouseEvent>
#include <QPainter>
#include <QTest>

#include "drawingcanvas.hpp"
#include "drawingtest.hpp"
#include "imageeditordialog.hpp"
#include "pattern.hpp"
#include "strokerenderer.hpp"

namespace
{
	QImage blankImage(QSize size = QSize(100, 80))
	{
		QImage image(size, QImage::Format_ARGB32_Premultiplied);
		image.fill(Qt::white);
		return image;
	}

	int coloredSpanAtColumn(const QImage& image, int column)
	{
		int count = 0;
		for (int y = 0; y < image.height(); ++y)
		{
			if (image.pixelColor(column, y) != QColor(Qt::white))
			{
				++count;
			}
		}
		return count;
	}

	void sendMouse(
		QWidget& widget,
		QEvent::Type type,
		const QPointF& pos,
		Qt::MouseButton button,
		Qt::MouseButtons buttons
	)
	{
		QMouseEvent event(
			type, pos, widget.mapToGlobal(pos.toPoint()), button, buttons, Qt::NoModifier
		);
		QCoreApplication::sendEvent(&widget, &event);
	}
} // namespace

void DrawingTest::rendererDotsLinesClippingAndSerialization()
{
	const QImage base = blankImage();
	deck::Stroke dot;
	dot.m_color = QColor(Qt::red);
	dot.m_width = 6;
	dot.m_points = {QPointF(10, 10)};
	QVector<deck::Stroke> strokes{dot};
	QImage rendered = deck::StrokeRenderer::renderImage(base, strokes);
	QCOMPARE(rendered.pixelColor(10, 10), QColor(Qt::red));
	QCOMPARE(rendered.pixelColor(80, 60), QColor(Qt::white));

	deck::Stroke dotOne;
	dotOne.m_color = QColor(Qt::green);
	dotOne.m_width = 1;
	dotOne.m_points = {QPointF(30, 30)};
	rendered = deck::StrokeRenderer::renderImage(base, QVector<deck::Stroke>{dotOne});
	QVERIFY(rendered.pixelColor(30, 30) != QColor(Qt::white));

	deck::Stroke line;
	line.m_color = QColor(Qt::blue);
	line.m_width = 4;
	line.m_points = {QPointF(5, 40), QPointF(95, 40)};
	rendered = deck::StrokeRenderer::renderImage(base, QVector<deck::Stroke>{line});
	QCOMPARE(rendered.pixelColor(50, 40), QColor(Qt::blue));
	QVERIFY(rendered.pixelColor(50, 44) == QColor(Qt::white));

	deck::Stroke outside;
	outside.m_color = QColor(Qt::black);
	outside.m_width = 5;
	outside.m_points = {QPointF(-30, -20), QPointF(-5, -5)};
	rendered = deck::StrokeRenderer::renderImage(base, QVector<deck::Stroke>{outside});
	QCOMPARE(rendered, base);

	deck::Stroke crossing;
	crossing.m_color = QColor(Qt::magenta);
	crossing.m_width = 4;
	crossing.m_points = {QPointF(-20, 20), QPointF(120, 20)};
	rendered = deck::StrokeRenderer::renderImage(base, QVector<deck::Stroke>{crossing});
	QCOMPARE(rendered.pixelColor(0, 20), QColor(Qt::magenta));
	QCOMPARE(rendered.pixelColor(99, 20), QColor(Qt::magenta));
	QCOMPARE(rendered.pixelColor(50, 60), QColor(Qt::white));

	QVector<deck::Stroke> strokesRoundTrip{line, dot};
	const QByteArray document = deck::strokesDocumentToJson(strokesRoundTrip);
	QString error;
	const QVector<deck::Stroke> parsed = deck::strokesDocumentFromJson(document, &error);
	QVERIFY2(error.isEmpty(), qPrintable(error));
	QCOMPARE(parsed.size(), 2);
	QCOMPARE(parsed.at(0).m_color, QColor(Qt::blue));
	QCOMPARE(parsed.at(0).m_width, 4.0);
	QCOMPARE(parsed.at(0).m_points.size(), 2);
	QCOMPARE(parsed.at(0).m_points.at(1), QPointF(95, 40));
	QCOMPARE(parsed.at(1).m_points.at(0), QPointF(10, 10));
	QVERIFY(deck::strokesDocumentFromJson(QByteArrayLiteral("not json"), &error).isEmpty());
	QVERIFY(!error.isEmpty());
	QVERIFY(
		deck::strokesDocumentFromJson(QByteArrayLiteral("{\"version\":2,\"strokes\":[]}"), &error)
			.isEmpty()
	);
}

void DrawingTest::rendererPreservesWidthWhenPreviewIsScaled()
{
	const QImage base = blankImage();
	deck::Stroke line;
	line.m_color = QColor(Qt::black);
	line.m_width = 4;
	line.m_points = {QPointF(10, 40), QPointF(90, 40)};
	QImage identity(100, 80, QImage::Format_ARGB32_Premultiplied);
	identity.fill(Qt::white);
	QPainter identityPainter(&identity);
	deck::StrokeRenderer::render(identityPainter, {line}, base.size());
	identityPainter.end();
	QImage scaled(200, 160, QImage::Format_ARGB32_Premultiplied);
	scaled.fill(Qt::white);
	QPainter scaledPainter(&scaled);
	QTransform transform;
	transform.scale(2.0, 2.0);
	deck::StrokeRenderer::render(scaledPainter, {line}, base.size(), transform);
	scaledPainter.end();
	const int identitySpan = coloredSpanAtColumn(identity, 50);
	const int scaledSpan = coloredSpanAtColumn(scaled, 100);
	QVERIFY(identitySpan >= 2);
	QVERIFY2(
		scaledSpan >= identitySpan * 2 - 2,
		qPrintable(QStringLiteral("%1 vs %2").arg(identitySpan).arg(scaledSpan))
	);
	QVERIFY(scaledSpan <= identitySpan * 2 + 3);
	QVERIFY(scaled.pixelColor(20, 80) != QColor(Qt::white));
	QVERIFY(scaled.pixelColor(180, 80) != QColor(Qt::white));
}

void DrawingTest::canvasMapsPreviewToSourcePixelsAndUndoRedoWorks()
{
	QImage original = deck::testPattern(7, QSize(1280, 720));
	original.setDevicePixelRatio(1.5);
	DrawingCanvas canvas(original);
	canvas.resize(400, 300);
	const QRectF display = canvas.imageDisplayRect();
	QCOMPARE(display, QRectF(0, 37.5, 400, 225));
	QCOMPARE(canvas.mapWidgetToImage(QPointF(200, 150)), QPointF(640, 360));
	QCOMPARE(canvas.mapWidgetToImage(QPointF(0, 37.5)), QPointF(0, 0));
	QCOMPARE(canvas.mapWidgetToImage(QPointF(400, 262.5)), QPointF(1279, 719));
	QCOMPARE(canvas.mapWidgetToImage(QPointF(900, 900)), QPointF(1279, 719));
	QCOMPARE(canvas.mapWidgetToImage(QPointF(-50, -50)), QPointF(0, 0));

	sendMouse(canvas, QEvent::MouseButtonPress, QPointF(100, 100), Qt::LeftButton, Qt::LeftButton);
	sendMouse(canvas, QEvent::MouseMove, QPointF(150, 120), Qt::NoButton, Qt::LeftButton);
	sendMouse(canvas, QEvent::MouseMove, QPointF(220, 160), Qt::NoButton, Qt::LeftButton);
	sendMouse(canvas, QEvent::MouseButtonRelease, QPointF(220, 160), Qt::LeftButton, Qt::NoButton);
	QCOMPARE(canvas.strokes().size(), 1);
	QVERIFY(canvas.strokes().at(0).m_points.size() >= 2);
	QCOMPARE(canvas.strokes().at(0).m_points.constFirst(), QPointF(320, 200));
	QCOMPARE(canvas.strokes().at(0).m_points.constLast(), QPointF(704, 392));
	QVERIFY(canvas.canUndo());
	const QImage marked = canvas.renderedImage();
	QCOMPARE(marked.size(), original.size());
	QVERIFY(marked != deck::StrokeRenderer::renderImage(original, {}));

	canvas.undo();
	QVERIFY(canvas.strokes().isEmpty());
	QVERIFY(canvas.canRedo());
	QCOMPARE(canvas.renderedImage(), deck::StrokeRenderer::renderImage(original, {}));
	canvas.redo();
	QCOMPARE(canvas.strokes().size(), 1);

	sendMouse(canvas, QEvent::MouseButtonPress, QPointF(60, 80), Qt::LeftButton, Qt::LeftButton);
	sendMouse(canvas, QEvent::MouseButtonRelease, QPointF(60, 80), Qt::LeftButton, Qt::NoButton);
	QCOMPARE(canvas.strokes().size(), 2);
	QCOMPARE(canvas.strokes().at(1).m_points.size(), 1);

	canvas.clearStrokes();
	QVERIFY(canvas.strokes().isEmpty());
	canvas.undo();
	QCOMPARE(canvas.strokes().size(), 2);
	canvas.redo();
	QVERIFY(canvas.strokes().isEmpty());
	canvas.undo();
	canvas.undo();
	canvas.undo();
	QVERIFY(canvas.strokes().isEmpty());
	QVERIFY(!canvas.canUndo());
	canvas.redo();
	QCOMPARE(canvas.strokes().size(), 1);
}

void DrawingTest::imageEditorDialogReturnsStrokesAndRenderedImage()
{
	const QImage original = deck::testPattern(2, QSize(640, 360));
	ImageEditorDialog dialog(original);
	QVERIFY(dialog.strokes().isEmpty());
	QCOMPARE(dialog.renderedImage().size(), original.size());
	QCOMPARE(
		dialog.renderedImage().pixelColor(0, 0),
		deck::StrokeRenderer::renderImage(original, {}).pixelColor(0, 0)
	);
	auto* canvas = dialog.findChild<DrawingCanvas*>();
	QVERIFY(canvas);
	deck::Stroke stroke;
	stroke.m_color = QColor(Qt::yellow);
	stroke.m_width = 8;
	stroke.m_points = {QPointF(50, 50), QPointF(120, 60)};
	canvas->setStrokes({stroke});
	QCOMPARE(dialog.strokes().size(), 1);
	QCOMPARE(dialog.renderedImage().pixelColor(50, 50), QColor(Qt::yellow));
}

QTEST_MAIN(DrawingTest)
