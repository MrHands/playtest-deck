#include <QAction>
#include <QIcon>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QSystemTrayIcon>

#include "traycontroller.hpp"

TrayController::TrayController(QObject* parent) : QObject(parent)
{
	if (!QSystemTrayIcon::isSystemTrayAvailable())
	{
		return;
	}
	m_tray = new QSystemTrayIcon(icon(), this);
	m_menu = new QMenu;
	auto* showAction = m_menu->addAction(QStringLiteral("Show Playtest Deck"));
	auto* hideAction = m_menu->addAction(QStringLiteral("Hide"));
	m_menu->addSeparator();
	m_startAction = m_menu->addAction(QStringLiteral("Start session"));
	m_endAction = m_menu->addAction(QStringLiteral("End session"));
	m_menu->addSeparator();
	auto* settingsAction = m_menu->addAction(QStringLiteral("Settings…"));
	auto* quitAction = m_menu->addAction(QStringLiteral("Quit"));
	connect(showAction, &QAction::triggered, this, &TrayController::showWindow);
	connect(hideAction, &QAction::triggered, this, &TrayController::hideWindow);
	connect(m_startAction, &QAction::triggered, this, &TrayController::requestStart);
	connect(m_endAction, &QAction::triggered, this, &TrayController::requestEnd);
	connect(settingsAction, &QAction::triggered, this, &TrayController::requestSettings);
	connect(quitAction, &QAction::triggered, this, &TrayController::requestQuit);
	m_tray->setContextMenu(m_menu);
	connect(
		m_tray,
		&QSystemTrayIcon::activated,
		this,
		[this](QSystemTrayIcon::ActivationReason reason)
		{
			if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick)
			{
				showWindow();
			}
		}
	);
	m_tray->setToolTip(QStringLiteral("Playtest Deck"));
	refresh();
}

TrayController::~TrayController()
{
	if (m_tray)
	{
		m_tray->hide();
	}
	delete m_menu;
}

bool TrayController::isAvailable() const
{
	return m_tray != nullptr;
}

bool TrayController::isVisible() const
{
	return m_tray && m_tray->isVisible();
}

void TrayController::setController(deck::SessionController* controller)
{
	m_controller = controller;
	if (m_controller)
	{
		connect(
			m_controller, &deck::SessionController::stateChanged, this, &TrayController::refresh
		);
		connect(
			m_controller,
			&deck::SessionController::activeSessionChanged,
			this,
			&TrayController::refresh
		);
		connect(
			m_controller, &deck::SessionController::projectsChanged, this, &TrayController::refresh
		);
	}
	refresh();
}

void TrayController::show()
{
	if (m_tray)
	{
		m_tray->show();
	}
}

void TrayController::hide()
{
	if (m_tray)
	{
		m_tray->hide();
	}
}

void TrayController::refresh()
{
	if (!m_tray)
	{
		return;
	}
	if (!m_controller)
	{
		m_tray->setToolTip(QStringLiteral("Playtest Deck"));
		return;
	}
	const bool active = m_controller->activeSession() != nullptr;
	if (active)
	{
		const auto* session = m_controller->activeSession();
		m_tray->setToolTip(QStringLiteral("Playtest Deck · Live %1").arg(session->m_id));
	}
	else if (const auto* latest = m_controller->latestSession())
	{
		m_tray->setToolTip(QStringLiteral("Playtest Deck · %1 %2")
							   .arg(latest->m_id)
							   .arg(deck::sessionStatusName(latest->m_status)));
	}
	else
	{
		m_tray->setToolTip(QStringLiteral("Playtest Deck · Ready"));
	}
	if (m_startAction)
	{
		m_startAction->setEnabled(!active);
	}
	if (m_endAction)
	{
		m_endAction->setEnabled(active);
	}
}

void TrayController::showMessage(const QString& title, const QString& text, const QString& kind)
{
	if (!m_tray)
	{
		return;
	}
	const QSystemTrayIcon::MessageIcon icon = kind == QStringLiteral("error")
		? QSystemTrayIcon::Critical
		: kind == QStringLiteral("saved") ? QSystemTrayIcon::Information
										  : QSystemTrayIcon::NoIcon;
	m_tray->showMessage(title, text, icon, 4000);
}

QString TrayController::tooltip() const
{
	return m_tray ? m_tray->toolTip() : QString();
}

void TrayController::showWindow()
{
	emit showRequested();
}

void TrayController::hideWindow()
{
	emit hideRequested();
}

void TrayController::requestStart()
{
	emit startRequested();
}

void TrayController::requestEnd()
{
	emit endRequested();
}

void TrayController::requestSettings()
{
	emit settingsRequested();
}

void TrayController::requestQuit()
{
	emit quitRequested();
}

QIcon TrayController::icon() const
{
	QPixmap pixmap(64, 64);
	pixmap.fill(Qt::transparent);
	QPainter painter(&pixmap);
	painter.setRenderHint(QPainter::Antialiasing);
	painter.setPen(Qt::NoPen);
	painter.setBrush(QColor(QStringLiteral("#20222e")));
	painter.drawRoundedRect(QRectF(2, 2, 60, 60), 14, 14);
	const QList<QColor> colors{
		QColor(QStringLiteral("#baff68")),
		QColor(QStringLiteral("#ff839a")),
		QColor(QStringLiteral("#69d9ff")),
		QColor(QStringLiteral("#ffc174"))
	};
	for (int index = 0; index < colors.size(); ++index)
	{
		painter.setBrush(colors.at(index));
		const int x = 12 + (index % 2) * 22;
		const int y = 12 + (index / 2) * 22;
		painter.drawRoundedRect(QRectF(x, y, 18, 18), 4, 4);
	}
	return QIcon(pixmap);
}
