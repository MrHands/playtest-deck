#include <QSignalSpy>
#include <QTest>

#include "captureboundary.hpp"
#include "captureboundarytest.hpp"
#include "captureselector.hpp"
#include "captureservice.hpp"
#include "fakecapturebackend.hpp"
#include "pattern.hpp"

namespace
{
	deck::CaptureBoundaryConfig boundaryFor(
		const QRect& rectangle,
		bool fullWindow = false,
		const QString& hint = QStringLiteral("Target")
	)
	{
		deck::CaptureBoundaryConfig config;
		config.m_sourceKind = QStringLiteral("native-window");
		config.m_sourceHint = hint;
		config.m_pixelWidth = 640;
		config.m_pixelHeight = 360;
		config.m_scale = 1.5;
		config.m_rectangle = rectangle;
		config.m_fullWindow = fullWindow;
		return config;
	}

	deck::CaptureRequest
	requestFor(const QString& jobId, const deck::CaptureBoundaryConfig& boundary)
	{
		deck::CaptureRequest request;
		request.m_jobId = jobId;
		request.m_sessionKey = QStringLiteral("demo/session");
		request.m_project = QStringLiteral("demo");
		request.m_observationId = QStringLiteral("001");
		request.m_screenshotId = QStringLiteral("media-0001");
		request.m_relativePath = QStringLiteral("screenshots/001.png");
		request.m_boundary = boundary;
		request.m_hasBoundary = true;
		return request;
	}

	deck::CaptureSourceOption fakeSource()
	{
		deck::CaptureSourceOption source;
		source.m_kind = deck::CaptureSourceKind::NativeWindow;
		source.m_label = QStringLiteral("Target");
		source.m_hint = QStringLiteral("Target");
		source.m_nativeId = 42;
		source.m_scale = 1.5;
		return source;
	}
} // namespace

void CaptureBoundaryTest::boundaryValidationAndSourcePixelCrop()
{
	const QImage source = deck::testPattern(3);
	const QRect rect(27, 21, 309, 173);
	const auto boundary = deck::CaptureBoundary::fromConfig(boundaryFor(rect));
	QVERIFY(boundary.has_value());
	QVERIFY(boundary->isValid());
	QCOMPARE(boundary->toConfig().m_rectangle, rect);
	QCOMPARE(boundary->toConfig().m_pixelWidth, 640);
	QCOMPARE(boundary->scale(), 1.5);

	QImage cropped;
	QString error;
	QVERIFY2(boundary->resolveFrame(source, cropped, error), qPrintable(error));
	QCOMPARE(cropped.size(), rect.size());
	for (int y = 0; y < cropped.height(); ++y)
	{
		for (int x = 0; x < cropped.width(); ++x)
		{
			QCOMPARE(cropped.pixel(x, y), source.pixel(x + rect.x(), y + rect.y()));
		}
	}

	const auto invalidEmptyHint =
		deck::CaptureBoundary::fromConfig(boundaryFor(rect, false, QString()));
	QVERIFY(!invalidEmptyHint.has_value());
	const auto invalidOutside =
		deck::CaptureBoundary::fromConfig(boundaryFor(QRect(630, 350, 20, 20)));
	QVERIFY(!invalidOutside.has_value());
	deck::CaptureBoundaryConfig invalidFull = boundaryFor(QRect(10, 10, 100, 100), true);
	QVERIFY(!deck::CaptureBoundary::fromConfig(invalidFull).has_value());

	deck::CaptureBoundaryConfig badPixel = boundaryFor(rect);
	badPixel.m_pixelWidth = 0;
	QVERIFY(!deck::CaptureBoundary::fromConfig(badPixel).has_value());

	const auto roundTrip = deck::CaptureBoundary::fromConfig(boundary->toConfig());
	QVERIFY(roundTrip.has_value());
	QCOMPARE(roundTrip->sourceHint(), QStringLiteral("Target"));
	QCOMPARE(roundTrip->rectangle(), rect);
}

void CaptureBoundaryTest::sourceRelativeCoordinatesHandleNegativeOrigins()
{
	const QRect monitorGeometry(-1920, 0, 1920, 1080);
	const QRect target(-1800, 100, 300, 200);
	const QRect relative = deck::CaptureBoundary::sourceRelativeRect(target, monitorGeometry);
	QVERIFY(relative.isValid());
	QCOMPARE(relative, QRect(120, 100, 300, 200));
	QVERIFY(!deck::CaptureBoundary::sourceRelativeRect(QRect(-2000, 0, 200, 100), monitorGeometry)
				 .isValid());
	QVERIFY(!deck::CaptureBoundary::sourceRelativeRect(QRect(10, 10, 100, 100), monitorGeometry)
				 .isValid());
	QVERIFY(!deck::CaptureBoundary::sourceRelativeRect(QRect(), monitorGeometry).isValid());
}

void CaptureBoundaryTest::fullWindowFollowsGeometryWithoutWideningFixedBounds()
{
	const QRect fullRect(0, 0, 640, 360);
	const auto fixed = deck::CaptureBoundary::fromConfig(boundaryFor(QRect(10, 10, 200, 100)));
	const auto full = deck::CaptureBoundary::fromConfig(boundaryFor(fullRect, true));
	QVERIFY(fixed && full);
	QImage resized = deck::testPattern(9, QSize(800, 600));
	QImage cropped;
	QString error;
	QVERIFY(!fixed->resolveFrame(resized, cropped, error));
	QVERIFY(error.contains(QStringLiteral("geometry")));
	QVERIFY(cropped.isNull());
	error.clear();
	QVERIFY2(full->resolveFrame(resized, cropped, error), qPrintable(error));
	QCOMPARE(cropped.size(), QSize(800, 600));
	QCOMPARE(cropped.pixel(799, 599), resized.pixel(799, 599));
	QCOMPARE(cropped.pixel(0, 0), resized.pixel(0, 0));
}

void CaptureBoundaryTest::captureServiceCropsAndReleasesSharing()
{
	deck::FakeCaptureBackend backend;
	deck::CaptureService service(&backend);
	service.setSourceResolver(
		[](const deck::CaptureBoundaryConfig&)
		{
			return std::optional<deck::CaptureSourceOption>(fakeSource());
		}
	);
	QSignalSpy sharingSpy(&service, &deck::CaptureService::sharingChanged);
	QSignalSpy completedSpy(&service, &deck::CaptureService::captureCompleted);
	const deck::CaptureBoundaryConfig boundary = boundaryFor(QRect(32, 48, 256, 16));
	service.handleRequest(requestFor(QStringLiteral("job-1"), boundary));
	QVERIFY(service.isBusy());
	QCOMPARE(service.activeJobId(), QStringLiteral("job-1"));
	QCOMPARE(backend.startCount(), 1);
	QVERIFY(backend.isSharing());
	backend.emitFrame(deck::testPattern(17));
	QCOMPARE(completedSpy.count(), 1);
	const QImage cropped = completedSpy.at(0).at(1).value<QImage>();
	QCOMPARE(completedSpy.at(0).at(0).toString(), QStringLiteral("job-1"));
	QVERIFY(completedSpy.at(0).at(2).toString().isEmpty());
	QCOMPARE(cropped.size(), QSize(256, 16));
	const QImage source = deck::testPattern(17);
	for (int y = 0; y < cropped.height(); ++y)
	{
		for (int x = 0; x < cropped.width(); ++x)
		{
			QCOMPARE(cropped.pixel(x, y), source.pixel(x + 32, y + 48));
		}
	}
	QVERIFY(!backend.isSharing());
	QVERIFY(backend.stopCount() >= 1);
	QVERIFY(service.isBusy() == false);
	QVERIFY(sharingSpy.count() >= 2);
	QCOMPARE(sharingSpy.first().at(0).toBool(), true);
	QCOMPARE(sharingSpy.last().at(0).toBool(), false);
}

void CaptureBoundaryTest::captureServicePreservesPressOrderAcrossQueuedRequests()
{
	deck::FakeCaptureBackend backend;
	deck::CaptureService service(&backend);
	service.setSourceResolver(
		[](const deck::CaptureBoundaryConfig&)
		{
			return std::optional<deck::CaptureSourceOption>(fakeSource());
		}
	);
	QStringList completed;
	QMap<QString, QImage> images;
	connect(
		&service,
		&deck::CaptureService::captureCompleted,
		&service,
		[&](const QString& jobId, const QImage& image, const QString&)
		{
			completed.append(jobId);
			images.insert(jobId, image);
		}
	);
	service.handleRequest(requestFor(QStringLiteral("job-a"), boundaryFor(QRect(0, 0, 100, 50))));
	service.handleRequest(requestFor(QStringLiteral("job-b"), boundaryFor(QRect(200, 100, 80, 40)))
	);
	QCOMPARE(backend.startCount(), 1);
	backend.emitFrame(deck::testPattern(1));
	QCOMPARE(completed, QStringList{QStringLiteral("job-a")});
	QCOMPARE(backend.startCount(), 2);
	backend.emitFrame(deck::testPattern(2));
	QCOMPARE(completed, (QStringList{QStringLiteral("job-a"), QStringLiteral("job-b")}));
	QCOMPARE(images.value(QStringLiteral("job-a")).size(), QSize(100, 50));
	QCOMPARE(images.value(QStringLiteral("job-b")).size(), QSize(80, 40));
	QCOMPARE(images.value(QStringLiteral("job-a")).pixel(0, 0), deck::testPattern(1).pixel(0, 0));
	QCOMPARE(
		images.value(QStringLiteral("job-b")).pixel(0, 0), deck::testPattern(2).pixel(200, 100)
	);
	QVERIFY(!service.isBusy());
	QVERIFY(!backend.isSharing());
}

void CaptureBoundaryTest::captureServiceRejectsUnavailableSourceAndGeometryChange()
{
	deck::FakeCaptureBackend backend;
	deck::CaptureService service(&backend);
	service.setSourceResolver(
		[](const deck::CaptureBoundaryConfig&) -> std::optional<deck::CaptureSourceOption>
		{
			return std::nullopt;
		}
	);
	QString error;
	connect(
		&service,
		&deck::CaptureService::captureCompleted,
		&service,
		[&error](const QString&, const QImage& image, const QString& message)
		{
			error = message;
		}
	);
	service.handleRequest(
		requestFor(QStringLiteral("job-missing"), boundaryFor(QRect(0, 0, 10, 10)))
	);
	QVERIFY(error.contains(QStringLiteral("unavailable")));
	QCOMPARE(backend.startCount(), 0);
	QVERIFY(!service.isBusy());

	service.setSourceResolver(
		[](const deck::CaptureBoundaryConfig&)
		{
			return std::optional<deck::CaptureSourceOption>(fakeSource());
		}
	);
	error.clear();
	QImage completedImage;
	connect(
		&service,
		&deck::CaptureService::captureCompleted,
		&service,
		[&completedImage](const QString&, const QImage& image, const QString&)
		{
			completedImage = image;
		}
	);
	service.handleRequest(
		requestFor(QStringLiteral("job-resize"), boundaryFor(QRect(0, 0, 100, 50)))
	);
	backend.emitFrame(deck::testPattern(5, QSize(800, 600)));
	QVERIFY(error.contains(QStringLiteral("geometry")));
	QVERIFY(completedImage.isNull());
	QVERIFY(!backend.isSharing());
	QVERIFY(!service.isBusy());
}

void CaptureBoundaryTest::captureServiceCancelIgnoresLateCallbacks()
{
	deck::FakeCaptureBackend backend;
	deck::CaptureService service(&backend);
	service.setSourceResolver(
		[](const deck::CaptureBoundaryConfig&)
		{
			return std::optional<deck::CaptureSourceOption>(fakeSource());
		}
	);
	QSignalSpy cancelledSpy(&service, &deck::CaptureService::captureCancelled);
	QSignalSpy completedSpy(&service, &deck::CaptureService::captureCompleted);
	service.handleRequest(
		requestFor(QStringLiteral("job-cancel"), boundaryFor(QRect(0, 0, 100, 50)))
	);
	QVERIFY(backend.isSharing());
	service.cancel(QStringLiteral("job-cancel"));
	QCOMPARE(cancelledSpy.count(), 1);
	QCOMPARE(cancelledSpy.at(0).at(0).toString(), QStringLiteral("job-cancel"));
	QVERIFY(!backend.isSharing());
	backend.emitFrame(deck::testPattern(11));
	QCOMPARE(completedSpy.count(), 0);
	QVERIFY(!service.isBusy());

	service.handleRequest(requestFor(QStringLiteral("job-first"), boundaryFor(QRect(0, 0, 10, 10)))
	);
	service.handleRequest(requestFor(QStringLiteral("job-second"), boundaryFor(QRect(0, 0, 20, 20)))
	);
	QCOMPARE(backend.startCount(), 2);
	service.cancel(QStringLiteral("job-second"));
	QCOMPARE(cancelledSpy.count(), 2);
	backend.emitFrame(deck::testPattern(12));
	QCOMPARE(completedSpy.count(), 1);
	QCOMPARE(completedSpy.at(0).at(0).toString(), QStringLiteral("job-first"));
	QCOMPARE(backend.startCount(), 2);
	QVERIFY(!service.isBusy());
}

void CaptureBoundaryTest::captureServiceInteractiveSelectionAndCancellation()
{
	deck::FakeCaptureBackend backend;
	deck::CaptureService service(&backend);
	service.setSourceChooser(
		[](const QVector<deck::CaptureSourceOption>& options, auto done)
		{
			QVERIFY(!options.isEmpty());
			done(std::optional<deck::CaptureSourceOption>(fakeSource()));
		}
	);
	QImage frozenSeen;
	QRect requestedRect(40, 30, 120, 70);
	bool acceptSelection = true;
	service.setSelectionProvider(
		[&](const QImage& frozen, bool allowFullWindow, auto done)
		{
			frozenSeen = frozen;
			QVERIFY(allowFullWindow);
			done(acceptSelection, requestedRect, false);
		}
	);
	QList<deck::CaptureBoundaryConfig> boundaries;
	QSignalSpy completedSpy(&service, &deck::CaptureService::captureCompleted);
	QSignalSpy cancelledSpy(&service, &deck::CaptureService::captureCancelled);
	connect(
		&service,
		&deck::CaptureService::boundarySelected,
		&service,
		[&boundaries](const QString& project, const deck::CaptureBoundaryConfig& boundary)
		{
			QCOMPARE(project, QStringLiteral("demo"));
			boundaries.append(boundary);
		}
	);
	deck::CaptureRequest interactive;
	interactive.m_jobId = QStringLiteral("job-interactive");
	interactive.m_project = QStringLiteral("demo");
	interactive.m_sessionKey = QStringLiteral("demo/session");
	service.handleRequest(interactive);
	QCOMPARE(backend.startCount(), 1);
	backend.emitFrame(deck::testPattern(4));
	QCOMPARE(frozenSeen.size(), QSize(640, 360));
	QCOMPARE(completedSpy.count(), 1);
	QCOMPARE(completedSpy.at(0).at(1).value<QImage>().size(), QSize(120, 70));
	QCOMPARE(boundaries.size(), 1);
	QVERIFY(boundaries.at(0).isValid());
	QCOMPARE(boundaries.at(0).m_rectangle, QRect(40, 30, 120, 70));
	QCOMPARE(boundaries.at(0).m_sourceHint, QStringLiteral("Target"));
	QCOMPARE(boundaries.at(0).m_pixelWidth, 640);
	QVERIFY(!backend.isSharing());

	acceptSelection = false;
	QSignalSpy cancelInteractive(&service, &deck::CaptureService::captureCancelled);
	service.handleRequest(interactive);
	backend.emitFrame(deck::testPattern(4));
	QCOMPARE(cancelInteractive.count(), 1);
	QVERIFY(!backend.isSharing());
	QCOMPARE(boundaries.size(), 1);

	acceptSelection = true;
	requestedRect = QRect(0, 0, 640, 360);
	service.setSelectionProvider(
		[&](const QImage& frozen, bool allowFullWindow, auto done)
		{
			Q_UNUSED(frozen);
			QVERIFY(allowFullWindow);
			done(true, QRect(0, 0, 640, 360), true);
		}
	);
	service.handleRequest(interactive);
	backend.emitFrame(deck::testPattern(4));
	QCOMPARE(boundaries.size(), 2);
	QVERIFY(boundaries.at(1).m_fullWindow);
	QCOMPARE(boundaries.at(1).m_rectangle, QRect(0, 0, 640, 360));
}

void CaptureBoundaryTest::captureServiceSourceFailureAndTimeout()
{
	deck::FakeCaptureBackend backend;
	deck::CaptureService service(&backend);
	service.setSourceResolver(
		[](const deck::CaptureBoundaryConfig&)
		{
			return std::optional<deck::CaptureSourceOption>(fakeSource());
		}
	);
	QSignalSpy completedSpy(&service, &deck::CaptureService::captureCompleted);
	service.handleRequest(requestFor(QStringLiteral("job-fail"), boundaryFor(QRect(0, 0, 10, 10))));
	backend.fail(QStringLiteral("Capture source closed, minimized or was revoked. Reselect it."));
	QCOMPARE(completedSpy.count(), 1);
	QVERIFY(completedSpy.at(0).at(2).toString().contains(QStringLiteral("closed")));
	QVERIFY(!service.isBusy());
	QVERIFY(!backend.isSharing());

	service.setCaptureTimeoutMs(25);
	service.handleRequest(
		requestFor(QStringLiteral("job-timeout"), boundaryFor(QRect(0, 0, 10, 10)))
	);
	QTRY_COMPARE_WITH_TIMEOUT(completedSpy.count(), 2, 2000);
	QVERIFY(completedSpy.at(1).at(2).toString().contains(QStringLiteral("timed out")));
	QVERIFY(!backend.isSharing());
}

void CaptureBoundaryTest::selectorMapsLogicalPreviewToSourcePixels()
{
	const QRectF widget(0, 0, 800, 800);
	const QRectF display = CaptureSelector::imageDisplayRect(QSize(640, 360), widget);
	QCOMPARE(display, QRectF(0, 175, 800, 450));
	const QRect full = CaptureSelector::mapLogicalRectToPixels(display, display, QSize(640, 360));
	QCOMPARE(full, QRect(0, 0, 640, 360));
	const QRect middle = CaptureSelector::mapLogicalRectToPixels(
		QRectF(200, 175, 400, 225), display, QSize(640, 360)
	);
	QCOMPARE(middle, QRect(160, 0, 320, 180));
	const QRect clamped = CaptureSelector::mapLogicalRectToPixels(
		QRectF(-100, -100, 1000, 1000), display, QSize(640, 360)
	);
	QCOMPARE(clamped, QRect(0, 0, 640, 360));
	QVERIFY(
		CaptureSelector::mapLogicalRectToPixels(QRectF(900, 700, 50, 50), display, QSize(640, 360))
			.isEmpty()
	);

	QImage fractional = deck::testPattern(6, QSize(1280, 720));
	fractional.setDevicePixelRatio(1.5);
	const QRectF fractionalDisplay =
		CaptureSelector::imageDisplayRect(fractional.size(), QRectF(0, 0, 400, 300));
	QVERIFY(fractionalDisplay.isValid());
	QCOMPARE(
		CaptureSelector::mapLogicalRectToPixels(
			fractionalDisplay, fractionalDisplay, fractional.size()
		),
		QRect(0, 0, 1280, 720)
	);
	QCOMPARE(
		CaptureSelector::clampToImage(QRect(-10, -10, 50, 50), QSize(640, 360)), QRect(0, 0, 40, 40)
	);
	QVERIFY(CaptureSelector::clampToImage(QRect(700, 400, 50, 50), QSize(640, 360)).isEmpty());
	QVERIFY(CaptureSelector::imageDisplayRect(QSize(), widget).isEmpty());
	QVERIFY(CaptureSelector::mapLogicalRectToPixels(QRectF(), QRectF(), QSize()).isEmpty());
}

QTEST_MAIN(CaptureBoundaryTest)
