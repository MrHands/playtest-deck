#pragma once

#include <QTimer>
#include <QWidget>

class PatternWindow : public QWidget
{
public:
	explicit PatternWindow(bool frameless = false);

protected:
	void paintEvent(QPaintEvent*) override;

private:
	QTimer m_timer;
	quint32 m_frame = 0;
};
