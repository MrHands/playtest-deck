#pragma once

#include <QCapturableWindow>
#include <QPointer>
#include <QScreen>
#include <QString>

struct ProbeSource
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
