#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFutureWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QSaveFile>
#include <QScreen>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QtConcurrentRun>
#include <cstdio>

#include "capture/capturestream.hpp"
#include "capture/framebuffer.hpp"
#include "capture/pattern.hpp"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

qint64 nativeFrameAgeUs(qint64 sourceTimeUs)
{
#ifdef Q_OS_WIN
	LARGE_INTEGER counter{};
	LARGE_INTEGER frequency{};
	if (sourceTimeUs >= 0 && QueryPerformanceCounter(&counter) &&
		QueryPerformanceFrequency(&frequency))
	{
		const qint64 nowUs = counter.QuadPart / frequency.QuadPart * 1000000 +
			counter.QuadPart % frequency.QuadPart * 1000000 / frequency.QuadPart;
		return nowUs - sourceTimeUs;
	}
#else
	Q_UNUSED(sourceTimeUs);
#endif
	return -1;
}

class PatternWindow : public QWidget
{
public:
	explicit PatternWindow(bool frameless = false)
	{
		setWindowTitle("Playtest Deck changing capture target");
		if (frameless)
		{
			setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
		}
		resize(640, 360);
		m_timer.setInterval(50);
		connect(
			&m_timer,
			&QTimer::timeout,
			this,
			[this]
			{
				++m_frame;
				update();
			}
		);
		m_timer.start();
	}

protected:
	void paintEvent(QPaintEvent*) override
	{
		QPainter painter(this);
		painter.drawImage(rect(), deck::testPattern(m_frame));
	}

private:
	QTimer m_timer;
	quint32 m_frame = 0;
};

struct Source
{
	enum Kind
	{
		Synthetic,
		Screen,
		Window,
		NativeWindow,
		NativeDisplay,
		Portal
	} m_kind;
	QString m_label;
	QPointer<QScreen> m_screen;
	QCapturableWindow m_window;
	quintptr m_nativeId = 0;
};

class Probe : public QWidget
{
public:
	explicit Probe(bool syntheticOnly = false) : m_syntheticOnly(syntheticOnly)
	{
		setWindowTitle("Playtest Deck | Phase 1 capture probe");
		resize(900, 760);
		m_clock.start();
		auto* layout = new QVBoxLayout(this);
		auto* notice = new QLabel("Capture experiment only. No sessions, microphone, video "
								  "recording or startup integration.");
		notice->setWordWrap(true);
		layout->addWidget(notice);
		m_sources = new QComboBox;
		layout->addWidget(m_sources);
		auto* refresh = new QPushButton("Refresh sources (stops sharing)");
		layout->addWidget(refresh);
		auto* start = new QPushButton("Select source / Start sharing");
		layout->addWidget(start);
		auto* stop = new QPushButton("Stop sharing / Release source");
		layout->addWidget(stop);
		m_persistent =
			new QCheckBox("Persistent stream (unchecked: authorize/start again per shot)");
		m_persistent->setChecked(true);
		layout->addWidget(m_persistent);
		auto* form = new QFormLayout;
		const QStringList labels{"Source pixel X", "Source pixel Y", "Pixel width", "Pixel height"};
		for (int i = 0; i < 4; ++i)
		{
			m_bounds[i] = new QSpinBox;
			m_bounds[i]->setRange(0, 32768);
			m_bounds[i]->setValue(i == 2 ? 640 : i == 3 ? 360 : 0);
			form->addRow(labels[i], m_bounds[i]);
		}
		layout->addLayout(form);
		auto* capture = new QPushButton("Hide probe, capture selected rectangle, return");
		layout->addWidget(capture);
		auto* batch = new QPushButton("Ten hidden captures (no files until Save)");
		layout->addWidget(batch);
		auto* save = new QPushButton("Save last frozen PNG and metrics");
		layout->addWidget(save);
		m_preview = new QLabel("No frozen frame");
		m_preview->setMinimumSize(320, 180);
		m_preview->setAlignment(Qt::AlignCenter);
		layout->addWidget(m_preview, 1);
		m_log = new QTextEdit;
		m_log->setReadOnly(true);
		m_log->setMaximumHeight(150);
		layout->addWidget(m_log);
		m_timeout.setSingleShot(true);
		m_settle.setSingleShot(true);
		m_settle.setTimerType(Qt::PreciseTimer);
		connect(
			&m_settle,
			&QTimer::timeout,
			this,
			[this]
			{
				if (m_remaining <= 0)
				{
					return;
				}
				m_pending = true;
				m_acceptedSequence = m_buffer.sequence();
				if (!m_sharing)
				{
					startStream();
				}
			}
		);
		connect(
			&m_timeout,
			&QTimer::timeout,
			this,
			[this]
			{
				fail("Capture timed out. Permission, source closure or stale stream; no image "
					 "saved.");
			}
		);
		connect(
			refresh,
			&QPushButton::clicked,
			this,
			[this]
			{
				refreshSources();
			}
		);
		connect(
			start,
			&QPushButton::clicked,
			this,
			[this]
			{
				if (select())
				{
					startStream();
				}
			}
		);
		connect(
			stop,
			&QPushButton::clicked,
			this,
			[this]
			{
				release();
			}
		);
		connect(
			m_sources,
			&QComboBox::currentIndexChanged,
			this,
			[this]
			{
				release();
				m_selected = -1;
			}
		);
		connect(
			m_persistent,
			&QCheckBox::toggled,
			this,
			[this]
			{
				release();
			}
		);
		connect(
			capture,
			&QPushButton::clicked,
			this,
			[this]
			{
				begin(1);
			}
		);
		connect(
			batch,
			&QPushButton::clicked,
			this,
			[this]
			{
				begin(10);
			}
		);
		connect(
			save,
			&QPushButton::clicked,
			this,
			[this]
			{
				saveFrame();
			}
		);
		connect(
			&m_stream,
			&deck::CaptureStream::failed,
			this,
			[this](const QString& message)
			{
				fail(message);
			}
		);
		connect(
			&m_stream,
			&deck::CaptureStream::frameReady,
			this,
			[this](const QImage& image, qint64 sourceTimeUs)
			{
				receive(image, sourceTimeUs);
			}
		);
		connect(
			&m_writer,
			&QFutureWatcher<QString>::finished,
			this,
			[this]
			{
				note(
					m_writer.result().isEmpty() ? "Saved cropped PNG and metrics."
												: m_writer.result()
				);
				if (m_smoke)
				{
					const bool passed = m_writer.result().isEmpty() && m_metrics.size() == 10;
					std::printf(
						"%s\n",
						QJsonDocument(QJsonObject{
										  {"synthetic", !m_smokeDesktop},
										  {"hiddenProbe", true},
										  {"fileWritesVerified", passed},
										  {"frames", m_metrics}
									  })
							.toJson(QJsonDocument::Compact)
							.constData()
					);
					QApplication::exit(passed ? 0 : 1);
				}
			}
		);
		refreshSources();
	}

	~Probe() override
	{
		m_stream.stop();
		m_writer.waitForFinished();
	}

	void smokeTest(quintptr nativeWindow = 0, QSize pixels = {})
	{
		m_smoke = true;
		m_smokeDirectory = std::make_unique<QTemporaryDir>();
		if (!m_smokeDirectory->isValid())
		{
			fail("Cannot create a temporary output directory for smoke verification.");
			return;
		}
		if (nativeWindow)
		{
			m_smokeDesktop = true;
			int index = -1;
			for (int i = 0; i < m_choices.size(); ++i)
			{
				if (m_choices[i].m_kind == Source::NativeWindow &&
					m_choices[i].m_nativeId == nativeWindow)
				{
					index = i;
					break;
				}
			}
			if (index < 0)
			{
				fail("Generated WGC smoke target not found.");
				return;
			}
			m_sources->setCurrentIndex(index);
			m_bounds[2]->setValue(pixels.width());
			m_bounds[3]->setValue(pixels.height());
		}
		begin(10);
	}

private:
	void note(const QString& text)
	{
		m_log->append(text.toHtmlEscaped());
	}
	void release()
	{
		m_pending = false;
		m_remaining = 0;
		m_timeout.stop();
		m_settle.stop();
		m_stream.stop();
		m_buffer.clear();
		m_sharing = false;
		m_sourceSize = {};
		note("Sharing OFF. In-memory latest frame released.");
	}
	void fail(const QString& message)
	{
		release();
		m_frozen = {};
		m_preview->clear();
		note("ERROR: " + message);
		show();
		if (m_smoke)
		{
			std::fprintf(stderr, "%s\n", qPrintable(message));
			QApplication::exit(1);
		}
	}
	void refreshSources()
	{
		release();
		m_selected = -1;
		m_sources->clear();
		m_choices.clear();
		auto add = [this](Source source)
		{
			m_sources->addItem(source.m_label);
			m_choices.append(source);
		};
		add({Source::Synthetic, "TEST DOUBLE: generated pixels (not desktop evidence)", {}, {}, 0});
		if (m_syntheticOnly)
		{
			note("Synthetic-only mode: no desktop enumeration or authorization.");
			return;
		}
#ifdef Q_OS_WIN
		EnumWindows(
			[](HWND window, LPARAM context) -> BOOL
			{
				if (!IsWindowVisible(window) || GetWindowTextLengthW(window) == 0)
				{
					return TRUE;
				}
				wchar_t title[1024]{};
				GetWindowTextW(window, title, 1024);
				auto* probe = reinterpret_cast<Probe*>(context);
				if (window == reinterpret_cast<HWND>(probe->winId()))
				{
					return TRUE;
				}
				Source source{
					Source::NativeWindow,
					"WGC window: " + QString::fromWCharArray(title),
					{},
					{},
					reinterpret_cast<quintptr>(window)
				};
				probe->m_sources->addItem(source.m_label);
				probe->m_choices.append(source);
				return TRUE;
			},
			reinterpret_cast<LPARAM>(this)
		);
		EnumDisplayMonitors(
			nullptr,
			nullptr,
			[](HMONITOR monitor, HDC, LPRECT, LPARAM context) -> BOOL
			{
				MONITORINFOEXW info{};
				info.cbSize = sizeof(info);
				GetMonitorInfoW(monitor, &info);
				auto* probe = reinterpret_cast<Probe*>(context);
				Source source{
					Source::NativeDisplay,
					"WGC display: " + QString::fromWCharArray(info.szDevice),
					{},
					{},
					reinterpret_cast<quintptr>(monitor)
				};
				probe->m_sources->addItem(source.m_label);
				probe->m_choices.append(source);
				return TRUE;
			},
			reinterpret_cast<LPARAM>(this)
		);
#endif
		if (QGuiApplication::platformName().startsWith("wayland"))
		{
			add(
				{Source::Portal,
				 "Qt ScreenCast portal: choose ONE display (Qt 6.8 limitation)",
				 {},
				 {},
				 0}
			);
		}
		else
		{
			for (auto* screen : QGuiApplication::screens())
			{
				add({Source::Screen, "Qt display: " + screen->name(), screen, {}, 0});
			}
			for (const auto& window : QWindowCapture::capturableWindows())
			{
				if (window.description() == windowTitle())
				{
					continue;
				}
				add({Source::Window, "Qt window: " + window.description(), {}, window, 0});
			}
		}
		note("Sources refreshed. Nothing is authorized until Select source or Capture.");
	}
	bool select()
	{
		const int index = m_sources->currentIndex();
		if (index < 0 || index >= m_choices.size())
		{
			fail("Select a source first.");
			return false;
		}
		m_selected = index;
		return true;
	}
	void startStream()
	{
		if (m_selected < 0)
		{
			return;
		}
		m_buffer.clear();
		m_sourceSize = {};
		m_sharing = true;
		m_startedMs = m_clock.elapsed();
		const auto source = m_choices.at(m_selected);
		note("Sharing REQUESTED: " + source.m_label + ". Stop sharing releases authorization.");
		switch (source.m_kind)
		{
		case Source::Synthetic:
			m_stream.startSynthetic();
			break;
		case Source::Screen:
			m_stream.startScreen(source.m_screen);
			break;
		case Source::Portal:
			m_stream.startScreen(QGuiApplication::primaryScreen());
			break;
		case Source::Window:
			m_stream.startWindow(source.m_window);
			break;
		case Source::NativeWindow:
			m_stream.startNative(source.m_nativeId, false);
			break;
		case Source::NativeDisplay:
			m_stream.startNative(source.m_nativeId, true);
			break;
		}
	}
	void begin(int count)
	{
		if (m_pending || m_remaining > 0)
		{
			return;
		}
		if (!select())
		{
			return;
		}
		m_frozen = {};
		m_preview->clear();
		m_metrics = {};
		m_remaining = count;
		request();
	}
	void request()
	{
		m_commandMs = m_clock.elapsed();
		m_pending = false;
		hide();
		m_timeout.start(10000);
		// A compositor settling interval, not a proof of deck exclusion. Require a later frame too.
		m_settle.start(250);
	}
	void receive(const QImage& image, qint64 sourceTimeUs)
	{
		if (!m_sharing)
		{
			return;
		}
		if (!m_sourceSize.isEmpty() && m_sourceSize != image.size())
		{
			fail("Source geometry changed. Reselect bounds; no wider capture is substituted.");
			return;
		}
		const bool first = m_sourceSize.isEmpty();
		m_sourceSize = image.size();
		if (!m_buffer.push(image, m_clock.elapsed(), sourceTimeUs))
		{
			fail("Invalid or non-increasing source frame. Reselect the source.");
			return;
		}
		if (first)
		{
			note(QString("Sharing ACTIVE: %1x%2 source pixels; first-frame latency %3 ms")
					 .arg(image.width())
					 .arg(image.height())
					 .arg(m_clock.elapsed() - m_startedMs));
		}
		if (!m_pending || m_buffer.sequence() <= m_acceptedSequence)
		{
			return;
		}
		QString error;
		const QRect pixels(
			m_bounds[0]->value(), m_bounds[1]->value(), m_bounds[2]->value(), m_bounds[3]->value()
		);
		auto frozen = m_buffer.freeze(pixels, m_clock.elapsed(), 250, error);
		if (!frozen)
		{
			fail(error);
			return;
		}
		if (m_smokeDesktop)
		{
			if (image.pixelColor(4, 4) != QColor(Qt::red) ||
				image.pixelColor(image.width() - 5, 4) != QColor(Qt::green) ||
				image.pixelColor(4, image.height() - 5) != QColor(Qt::blue) ||
				image.pixelColor(image.width() - 5, image.height() - 5) != QColor(Qt::yellow))
			{
				fail("Hidden-probe capture does not match the generated target corners.");
				return;
			}
			if (image == m_previousSmoke)
			{
				return;
			}
			m_previousSmoke = image;
		}
		m_frozen = frozen->m_image;
		m_frozenSource = m_choices.at(m_selected).m_label;
		m_frozenBounds = pixels;
		m_frozenPersistent = m_persistent->isChecked();
		const auto kind = m_choices.at(m_selected).m_kind;
		const bool isNative = kind == Source::NativeWindow || kind == Source::NativeDisplay;
		m_sourceAgeQualified = isNative;
		m_metrics.append(QJsonObject{
			{"sequence", qint64(frozen->m_sequence)},
			{"sourceTimeUs", frozen->m_sourceTimeUs},
			{"sourceAgeUs", isNative ? nativeFrameAgeUs(frozen->m_sourceTimeUs) : -1},
			{"deliveryAgeMs", m_clock.elapsed() - frozen->m_receivedMs},
			{"commandToFrameMs", m_clock.elapsed() - m_commandMs},
			{"sourceWidth", m_sourceSize.width()},
			{"sourceHeight", m_sourceSize.height()}
		});
		m_pending = false;
		m_timeout.stop();
		--m_remaining;
		if (!m_persistent->isChecked())
		{
			m_stream.stop();
			m_sharing = false;
			m_buffer.clear();
		}
		if (m_remaining > 0)
		{
			request();
		}
		else
		{
			m_preview->setPixmap(QPixmap::fromImage(m_frozen).scaled(
				780, 300, Qt::KeepAspectRatio, Qt::SmoothTransformation
			));
			note(QString("Captured %1 frame(s). Last command-to-frame %2 ms. Delivery age is NOT "
						 "source age.")
					 .arg(m_metrics.size())
					 .arg(m_clock.elapsed() - m_commandMs));
			show();
			if (m_smoke)
			{
				m_stream.stop();
				writeFrame(m_smokeDirectory->filePath("capture.png"));
			}
		}
	}
	void saveFrame()
	{
		if (m_frozen.isNull() || m_writer.isRunning())
		{
			note("Capture a fresh frame first; wait for any active save.");
			return;
		}
		const auto path = QFileDialog::getSaveFileName(
			this, "Save cropped evidence outside legacy sessions", {}, "PNG (*.png)"
		);
		if (path.isEmpty())
		{
			return;
		}
		writeFrame(path);
	}
	void writeFrame(const QString& path)
	{
		QJsonObject metadata{
			{"qtVersion", qVersion()},
			{"platform", QGuiApplication::platformName()},
			{"utc", QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
			{"source", m_frozenSource},
			{"persistent", m_frozenPersistent},
			{"x", m_frozenBounds.x()},
			{"y", m_frozenBounds.y()},
			{"width", m_frozen.width()},
			{"height", m_frozen.height()},
			{"frames", m_metrics},
			{"sourceAgeQualified", m_sourceAgeQualified}
		};
		m_writer.setFuture(QtConcurrent::run(
			[path, image = m_frozen, metadata, verify = m_smoke]
			{
				QSaveFile png(path);
				if (!png.open(QIODevice::WriteOnly) || !image.save(&png, "PNG") || !png.commit())
				{
					return QString("PNG save failed: ") + png.errorString();
				}
				QSaveFile json(path + ".json");
				const auto bytes = QJsonDocument(metadata).toJson();
				if (!json.open(QIODevice::WriteOnly) || json.write(bytes) != bytes.size() ||
					!json.commit())
				{
					return QString("PNG saved but metrics failed: ") + json.errorString();
				}
				if (verify)
				{
					QFile savedMetrics(path + ".json");
					if (QImage(path) != image || !savedMetrics.open(QIODevice::ReadOnly) ||
						QJsonDocument::fromJson(savedMetrics.readAll()).object() != metadata)
					{
						return QString(
							"Saved image or metrics failed exact round-trip verification."
						);
					}
				}
				return QString();
			}
		));
	}

	deck::CaptureStream m_stream;
	deck::FrameBuffer m_buffer;
	QElapsedTimer m_clock;
	QTimer m_timeout;
	QTimer m_settle;
	QFutureWatcher<QString> m_writer;
	QList<Source> m_choices;
	QComboBox* m_sources;
	QCheckBox* m_persistent;
	QSpinBox* m_bounds[4]{};
	QLabel* m_preview;
	QTextEdit* m_log;
	QImage m_frozen;
	QString m_frozenSource;
	QRect m_frozenBounds;
	QJsonArray m_metrics;
	QSize m_sourceSize;
	int m_selected = -1;
	int m_remaining = 0;
	bool m_pending = false;
	bool m_sharing = false;
	bool m_smoke = false;
	bool m_syntheticOnly = false;
	std::unique_ptr<QTemporaryDir> m_smokeDirectory;
	bool m_smokeDesktop = false;
	QImage m_previousSmoke;
	bool m_sourceAgeQualified = false;
	bool m_frozenPersistent = false;
	quint64 m_acceptedSequence = 0;
	qint64 m_commandMs = 0;
	qint64 m_startedMs = 0;
};

int verifyDesktop(QApplication& app, bool native, bool perShot, bool display)
{
#ifndef Q_OS_WIN
	if (native)
	{
		std::fprintf(stderr, "Windows Graphics Capture requires an interactive Windows host.\n");
		return 1;
	}
#endif
	PatternWindow target(true);
	if (app.arguments().contains("--fullscreen-target"))
	{
		target.showFullScreen();
	}
	else
	{
		target.show();
	}
	QWidget cover;
	if (app.arguments().contains("--covered"))
	{
		cover.setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
		cover.setGeometry(target.frameGeometry());
		cover.setAutoFillBackground(true);
		auto palette = cover.palette();
		palette.setColor(QPalette::Window, Qt::magenta);
		cover.setPalette(palette);
		cover.show();
	}
	deck::CaptureStream stream;
	deck::FrameBuffer buffer;
	QElapsedTimer clock;
	clock.start();
	qint64 commandMs = 0;
	QJsonArray frames;
	QImage previous;
	QRect targetPixels;
	QSize displayPixels;
	auto start = [&]
	{
		commandMs = clock.elapsed();
		buffer.clear();
#ifdef Q_OS_WIN
		const auto handle = reinterpret_cast<HWND>(target.winId());
		const auto monitor = MonitorFromWindow(handle, MONITOR_DEFAULTTONULL);
		if (display)
		{
			MONITORINFO info{};
			info.cbSize = sizeof(info);
			RECT bounds{};
			if (!monitor || !GetMonitorInfoW(monitor, &info) || !GetWindowRect(handle, &bounds))
			{
				std::fprintf(stderr, "Cannot establish target geometry on selected display.\n");
				app.exit(1);
				return;
			}
			targetPixels = QRect(
				bounds.left - info.rcMonitor.left,
				bounds.top - info.rcMonitor.top,
				bounds.right - bounds.left,
				bounds.bottom - bounds.top
			);
			displayPixels = QSize(
				info.rcMonitor.right - info.rcMonitor.left,
				info.rcMonitor.bottom - info.rcMonitor.top
			);
		}
		if (native)
		{
			stream.startNative(
				display ? reinterpret_cast<quintptr>(monitor) : quintptr(target.winId()), display
			);
			return;
		}
#else
		Q_UNUSED(native);
#endif
		if (display)
		{
			stream.startScreen(target.screen());
			return;
		}
		for (const auto& window : QWindowCapture::capturableWindows())
		{
			if (window.description() == target.windowTitle())
			{
				stream.startWindow(window);
				return;
			}
		}
		std::fprintf(stderr, "Test target not available through QWindowCapture.\n");
		app.exit(1);
	};
	QObject::connect(
		&stream,
		&deck::CaptureStream::failed,
		&app,
		[&](const QString& message)
		{
			std::fprintf(stderr, "%s\n", qPrintable(message));
			app.exit(1);
		}
	);
	QObject::connect(
		&stream,
		&deck::CaptureStream::frameReady,
		&app,
		[&](const QImage& image, qint64 sourceTimeUs)
		{
			QString error;
			if (display && image.size() != displayPixels)
			{
				std::fprintf(
					stderr, "Display source pixel size does not match monitor geometry.\n"
				);
				app.exit(1);
				return;
			}
			const auto evidence = display ? deck::cropPixels(image, targetPixels, error) : image;
			if (evidence.isNull())
			{
				std::fprintf(stderr, "Target not within one known display source.\n");
				app.exit(1);
				return;
			}
			if (evidence == previous)
			{
				return;
			}
			if (evidence.pixelColor(4, 4) != QColor(Qt::red) ||
				evidence.pixelColor(evidence.width() - 5, 4) != QColor(Qt::green) ||
				evidence.pixelColor(4, evidence.height() - 5) != QColor(Qt::blue) ||
				evidence.pixelColor(evidence.width() - 5, evidence.height() - 5) !=
					QColor(Qt::yellow))
			{
				std::fprintf(
					stderr, "Captured target corners do not match; no desktop support inferred.\n"
				);
				app.exit(1);
				return;
			}
			if (!buffer.push(image, clock.elapsed(), sourceTimeUs))
			{
				std::fprintf(stderr, "Frame buffer rejected source.\n");
				app.exit(1);
				return;
			}
			const QRect rect(
				(display ? targetPixels.x() : 0) + 32,
				(display ? targetPixels.y() : 0) + 48,
				256,
				16
			);
			const auto cropped = buffer.freeze(rect, clock.elapsed(), 250, error);
			if (!cropped)
			{
				std::fprintf(stderr, "%s\n", qPrintable(error));
				app.exit(1);
				return;
			}
			for (int y = 0; y < rect.height(); ++y)
			{
				for (int x = 0; x < rect.width(); ++x)
				{
					if (cropped->m_image.pixel(x, y) != image.pixel(x + rect.x(), y + rect.y()))
					{
						std::fprintf(stderr, "Native-frame crop mismatch.\n");
						app.exit(1);
						return;
					}
				}
			}
			frames.append(QJsonObject{
				{"sourceTimeUs", sourceTimeUs},
				{"sourceAgeUs", native ? nativeFrameAgeUs(sourceTimeUs) : -1},
				{"commandToFrameMs", clock.elapsed() - commandMs},
				{"sourceWidth", image.width()},
				{"sourceHeight", image.height()},
				{"pixelCropVerified", true},
				{"cornersVerified", true}
			});
			previous = evidence;
			if (frames.size() == 10)
			{
				stream.stop();
				std::printf(
					"%s\n",
					QJsonDocument(QJsonObject{
									  {"qtVersion", qVersion()},
									  {"platform", QGuiApplication::platformName()},
									  {"backend", native ? "WGC" : "Qt window"},
									  {"perShot", perShot},
									  {"covered", app.arguments().contains("--covered")},
									  {"fullscreenTarget",
									   app.arguments().contains("--fullscreen-target")},
									  {"display", display},
									  {"targetDpr", target.devicePixelRatioF()},
									  {"frames", frames}
								  })
						.toJson(QJsonDocument::Compact)
						.constData()
				);
				app.exit(0);
			}
			else if (perShot)
			{
				stream.stop();
				QTimer::singleShot(0, &app, start);
			}
			else
			{
				commandMs = clock.elapsed();
			}
		}
	);
	QTimer::singleShot(
		20000,
		&app,
		[&]
		{
			std::fprintf(stderr, "Desktop verification timed out.\n");
			app.exit(1);
		}
	);
	QTimer::singleShot(250, &app, start);
	return app.exec();
}

int main(int argc, char** argv)
{
	QApplication app(argc, argv);
	QApplication::setApplicationName("playtest-deck-probe");
	if (app.arguments().contains("--smoke-wgc"))
	{
#ifdef Q_OS_WIN
		app.setQuitOnLastWindowClosed(false);
		auto target = std::make_unique<PatternWindow>(true);
		target->show();
		Probe probe;
		probe.show();
		QTimer::singleShot(
			250,
			&probe,
			[&]
			{
				probe.smokeTest(
					quintptr(target->winId()),
					QSize(
						qRound(target->width() * target->devicePixelRatioF()),
						qRound(target->height() * target->devicePixelRatioF())
					)
				);
			}
		);
		if (app.arguments().contains("--close-target"))
		{
			QTimer::singleShot(
				1500,
				&probe,
				[&]
				{
					target.reset();
				}
			);
		}
		if (app.arguments().contains("--resize-target"))
		{
			QTimer::singleShot(
				1500,
				&probe,
				[&]
				{
					target->resize(800, 450);
				}
			);
		}
		if (app.arguments().contains("--minimize-target"))
		{
			QTimer::singleShot(
				1500,
				&probe,
				[&]
				{
					target->showMinimized();
				}
			);
		}
		return app.exec();
#else
		std::fprintf(stderr, "Native WGC smoke verification requires Windows.\n");
		return 1;
#endif
	}
	if (app.arguments().contains("--verify-wgc") || app.arguments().contains("--verify-qt") ||
		app.arguments().contains("--verify-wgc-display") ||
		app.arguments().contains("--verify-qt-display"))
	{
		return verifyDesktop(
			app,
			app.arguments().contains("--verify-wgc") ||
				app.arguments().contains("--verify-wgc-display"),
			app.arguments().contains("--per-shot"),
			app.arguments().contains("--verify-wgc-display") ||
				app.arguments().contains("--verify-qt-display")
		);
	}
	if (app.arguments().contains("--pattern"))
	{
		PatternWindow pattern;
		pattern.show();
		return app.exec();
	}
	Probe probe(app.arguments().contains("--smoke-test"));
	probe.show();
	if (app.arguments().contains("--smoke-test"))
	{
		QTimer::singleShot(
			0,
			&probe,
			[&probe]
			{
				probe.smokeTest();
			}
		);
	}
	return app.exec();
}
