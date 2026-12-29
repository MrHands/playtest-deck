#pragma once

#include <QImage>
#include <QObject>
#include <QThread>
#include <QtGlobal>
#include <atomic>

class WindowsCaptureWorker;

class WindowsCapture : public QObject
{
	Q_OBJECT

public:
	explicit WindowsCapture(QObject* parent = nullptr);
	~WindowsCapture() override;

	bool startWindow(quintptr nativeWindow);   // HWND of the window to capture
	bool startDisplay(quintptr nativeMonitor); // HMONITOR of the display to capture
	void stop();							   // stop capture and release the source

signals:
	void frameReady(const QImage& image, qint64 sourceTimeUs);
	void failed(const QString& message);

private:
	friend class WindowsCaptureWorker;
	WindowsCaptureWorker* m_worker;
	QThread m_thread;
	std::atomic<quint64> m_generation{0};
};
