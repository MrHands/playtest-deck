#pragma once

#include <QObject>
#include <QString>

#include "sessioncontroller.hpp"

class QAction;
class QMenu;
class QSystemTrayIcon;

class TrayController : public QObject
{
	Q_OBJECT
public:
	explicit TrayController(QObject* parent = nullptr);
	~TrayController() override;

	bool isAvailable() const;
	bool isVisible() const;
	void setController(deck::SessionController* controller);
	void show();
	void hide();
	void refresh();
	void showMessage(const QString& title, const QString& text, const QString& kind);
	QString tooltip() const;

public slots:
	void showWindow();
	void hideWindow();
	void requestStart();
	void requestEnd();
	void requestSettings();
	void requestQuit();

signals:
	void showRequested();
	void hideRequested();
	void startRequested();
	void endRequested();
	void settingsRequested();
	void quitRequested();

private:
	QIcon icon() const;

	deck::SessionController* m_controller = nullptr;
	QSystemTrayIcon* m_tray = nullptr;
	QMenu* m_menu = nullptr;
	QAction* m_startAction = nullptr;
	QAction* m_endAction = nullptr;
};
