#pragma once

#include <QImage>
#include <QTimer>

#include "capturebackend.hpp"

namespace deck
{
	class FakeCaptureBackend : public CaptureBackend
	{
		Q_OBJECT
	public:
		explicit FakeCaptureBackend(QObject* parent = nullptr);
		~FakeCaptureBackend() override;

		void startScreen(QScreen* screen) override;
		void startWindow(QCapturableWindow window) override;
		void startNative(quintptr id, bool display) override;
		void stop() override;
		bool isSharing() const override;
		QString sourceDescription() const override;

		void startSynthetic();
		void startManual(const QString& description = QStringLiteral("Fake capture source"));
		void emitFrame(const QImage& image, qint64 sourceTimeUs = -1);
		void fail(const QString& message);
		void setFailOnStart(const QString& message);
		void setSyntheticSize(QSize size);
		void setSyntheticIntervalMs(int milliseconds);
		int startCount() const;
		int stopCount() const;

	private:
		void begin(const QString& description);

		QTimer m_timer;
		QImage m_customFrame;
		QString m_description;
		QString m_failOnStart;
		QSize m_syntheticSize{640, 360};
		quint32 m_frame = 0;
		int m_startCount = 0;
		int m_stopCount = 0;
		bool m_sharing = false;
	};
} // namespace deck
