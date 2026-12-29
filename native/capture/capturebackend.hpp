#pragma once

#include <QCapturableWindow>
#include <QImage>
#include <QObject>
#include <QString>
#include <QtGlobal>

class QScreen;

namespace deck
{
	class CaptureBackend : public QObject
	{
		Q_OBJECT
	public:
		explicit CaptureBackend(QObject* parent = nullptr);
		~CaptureBackend() override;

		virtual void startScreen(QScreen* screen) = 0;
		virtual void startWindow(QCapturableWindow window) = 0;
		virtual void startNative(quintptr id, bool display) = 0;
		virtual void stop() = 0;
		virtual bool isSharing() const = 0;
		virtual QString sourceDescription() const = 0;

	signals:
		void frameReady(const QImage& image, qint64 sourceTimeUs);
		void failed(const QString& message);
		void sharingChanged(bool sharing, const QString& description);
	};
} // namespace deck
