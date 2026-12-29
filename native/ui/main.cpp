#include <QApplication>
#include <QTimer>
#include <cstdio>
#include <memory>

#include "desktopverification.hpp"
#include "patternwindow.hpp"
#include "probe.hpp"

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
