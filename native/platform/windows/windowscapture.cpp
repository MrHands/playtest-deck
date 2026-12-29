#include "windowscapture.hpp"
#include "windowscaptureworker.hpp"

WindowsCapture::WindowsCapture(QObject* parent)
	: QObject(parent), m_worker(new WindowsCaptureWorker(this))
{
	m_worker->moveToThread(&m_thread);
	connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
	m_thread.start();
}

WindowsCapture::~WindowsCapture()
{
	++m_generation;
	QMetaObject::invokeMethod(
		m_worker,
		[this]
		{
			m_worker->stop();
		},
		Qt::BlockingQueuedConnection
	);
	m_thread.quit();
	m_thread.wait();
}

bool WindowsCapture::startWindow(quintptr nativeWindow)
{
	const auto generation = ++m_generation;
	QMetaObject::invokeMethod(
		m_worker,
		[this, nativeWindow, generation]
		{
			m_worker->start(nativeWindow, false, generation);
		},
		Qt::QueuedConnection
	);
	return true;
}

bool WindowsCapture::startDisplay(quintptr nativeMonitor)
{
	const auto generation = ++m_generation;
	QMetaObject::invokeMethod(
		m_worker,
		[this, nativeMonitor, generation]
		{
			m_worker->start(nativeMonitor, true, generation);
		},
		Qt::QueuedConnection
	);
	return true;
}

void WindowsCapture::stop()
{
	++m_generation;
	QMetaObject::invokeMethod(
		m_worker,
		[this]
		{
			m_worker->stop();
		},
		Qt::QueuedConnection
	);
}
