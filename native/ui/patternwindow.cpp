#include <QPainter>

#include "capture/pattern.hpp"
#include "patternwindow.hpp"

PatternWindow::PatternWindow(bool frameless)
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

void PatternWindow::paintEvent(QPaintEvent*)
{
	QPainter painter(this);
	painter.drawImage(rect(), deck::testPattern(m_frame));
}
