#pragma once

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QImage>
#include <QJsonArray>
#include <QList>
#include <QRect>
#include <QSize>
#include <QString>
#include <QTimer>
#include <QWidget>
#include <memory>

#include "capturestream.hpp"
#include "fakecapturebackend.hpp"
#include "framebuffer.hpp"
#include "probesource.hpp"

class QCheckBox;
class QComboBox;
class QLabel;
class QSpinBox;
class QTemporaryDir;
class QTextEdit;

class Probe : public QWidget
{
public:
	explicit Probe(bool syntheticOnly = false);
	~Probe() override;
	void smokeTest(quintptr nativeWindow = 0, QSize pixels = {});

private:
	void note(const QString& text);
	void release();
	void fail(const QString& message);
	void refreshSources();
	bool select();
	void startStream();
	void begin(int count);
	void request();
	void receive(const QImage& image, qint64 sourceTimeUs);
	void saveFrame();
	void writeFrame(const QString& path);

	deck::CaptureStream m_stream;
	deck::FakeCaptureBackend m_fake;
	deck::FrameBuffer m_buffer;
	QElapsedTimer m_clock;
	QTimer m_timeout;
	QTimer m_settle;
	QFutureWatcher<QString> m_writer;
	QList<ProbeSource> m_choices;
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
