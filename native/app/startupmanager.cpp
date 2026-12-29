#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>

#include "startupmanager.hpp"

namespace deck
{
	namespace
	{
		constexpr const char* c_runValue = "PlaytestDeck";
		constexpr const char* c_unitName = "playtest-deck.service";

		QString quoteDesktopArgument(const QString& value)
		{
			QString escaped;
			for (const QChar character : value)
			{
				if (character == QLatin1Char('\\') || character == QLatin1Char('"') ||
					character == QLatin1Char('`') || character == QLatin1Char('$'))
				{
					escaped.append(QLatin1Char('\\'));
				}
				escaped.append(character);
			}
			return QStringLiteral("\"") + escaped + QStringLiteral("\"");
		}

		bool writeAtomically(const QString& path, const QByteArray& bytes, QString* error)
		{
			QDir().mkpath(QFileInfo(path).absolutePath());
			QSaveFile file(path);
			if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() ||
				!file.commit())
			{
				if (error)
				{
					*error = file.errorString();
				}
				return false;
			}
			return true;
		}

		QString configHome(const QString& testRoot)
		{
			if (!testRoot.isEmpty())
			{
				return QDir(testRoot).absoluteFilePath(QStringLiteral("config"));
			}
			QString config = qEnvironmentVariable("XDG_CONFIG_HOME");
			if (config.isEmpty())
			{
				config = QDir(QDir::homePath()).absoluteFilePath(QStringLiteral(".config"));
			}
			return config;
		}
	} // namespace

	StartupManager::StartupManager() = default;

	void StartupManager::setTestRoot(const QString& root)
	{
		m_testRoot = root;
	}

	void StartupManager::setMechanism(Mechanism mechanism)
	{
		m_mechanism = mechanism;
		m_mechanismSet = true;
	}

	StartupManager::Mechanism StartupManager::mechanism() const
	{
		return m_mechanismSet ? m_mechanism : preferredMechanism();
	}

	StartupManager::Mechanism StartupManager::preferredMechanism() const
	{
#ifdef Q_OS_WIN
		return Mechanism::WindowsRunKey;
#else
		return Mechanism::SystemdUserUnit;
#endif
	}

	QString StartupManager::windowsEntryPath() const
	{
		if (!m_testRoot.isEmpty())
		{
			return QDir(m_testRoot).absoluteFilePath(QStringLiteral("windows-run.txt"));
		}
		return {};
	}

	QString StartupManager::systemdUnitPath() const
	{
		return QDir(configHome(m_testRoot))
			.absoluteFilePath(QStringLiteral("systemd/user/playtest-deck.service"));
	}

	QString StartupManager::systemdWantsPath() const
	{
		return QDir(configHome(m_testRoot))
			.absoluteFilePath(
				QStringLiteral("systemd/user/graphical-session.target.wants/playtest-deck.service")
			);
	}

	QString StartupManager::xdgAutostartPath() const
	{
		return QDir(configHome(m_testRoot))
			.absoluteFilePath(QStringLiteral("autostart/playtest-deck.desktop"));
	}

	QString StartupManager::startupCommand(const QString& appExecutable) const
	{
		return quoteDesktopArgument(QFileInfo(appExecutable).absoluteFilePath()) +
			QStringLiteral(" --tray");
	}

	bool StartupManager::removeLinuxEntries(QString* error)
	{
		const QStringList paths{systemdUnitPath(), systemdWantsPath(), xdgAutostartPath()};
		for (const QString& path : paths)
		{
			if (QFileInfo::exists(path) && !QFile::remove(path))
			{
				if (error)
				{
					*error = QStringLiteral("Cannot remove startup entry: ") + path;
				}
				return false;
			}
		}
		return true;
	}

	bool StartupManager::removeAll(QString* error)
	{
#ifdef Q_OS_WIN
		if (m_testRoot.isEmpty())
		{
			QSettings settings(
				QStringLiteral(
					"HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"
				),
				QSettings::NativeFormat
			);
			settings.remove(QString::fromLatin1(c_runValue));
			settings.sync();
			if (settings.status() != QSettings::NoError)
			{
				if (error)
				{
					*error = QStringLiteral("Cannot update current-user startup registry entry");
				}
				return false;
			}
		}
		else
#endif
		{
			const QString path = windowsEntryPath();
			if (!path.isEmpty() && QFileInfo::exists(path) && !QFile::remove(path))
			{
				if (error)
				{
					*error = QStringLiteral("Cannot remove startup entry");
				}
				return false;
			}
		}
		return removeLinuxEntries(error);
	}

	StartupManager::Status StartupManager::status(const QString& appExecutable) const
	{
		Q_UNUSED(appExecutable);
		Status result;
		int enabledCount = 0;
		QStringList active;
#ifdef Q_OS_WIN
		if (m_testRoot.isEmpty())
		{
			QSettings settings(
				QStringLiteral(
					"HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"
				),
				QSettings::NativeFormat
			);
			if (settings.contains(QString::fromLatin1(c_runValue)))
			{
				++enabledCount;
				active.append(QStringLiteral("Windows current-user Run"));
				result.m_location = QStringLiteral("HKCU Run/") + QString::fromLatin1(c_runValue);
			}
		}
		else
#endif
		{
			const QString path = windowsEntryPath();
			if (!path.isEmpty() && QFileInfo::exists(path))
			{
				++enabledCount;
				active.append(QStringLiteral("Windows current-user Run"));
				result.m_location = path;
			}
		}
		if (QFileInfo::exists(systemdUnitPath()))
		{
			++enabledCount;
			active.append(QStringLiteral("systemd user unit"));
			if (result.m_location.isEmpty())
			{
				result.m_location = systemdUnitPath();
			}
		}
		if (QFileInfo::exists(xdgAutostartPath()))
		{
			++enabledCount;
			active.append(QStringLiteral("XDG autostart"));
			if (result.m_location.isEmpty())
			{
				result.m_location = xdgAutostartPath();
			}
		}
		result.m_enabled = enabledCount > 0;
		result.m_conflict = enabledCount > 1;
		result.m_mechanism = active.join(QStringLiteral(" + "));
		if (result.m_conflict)
		{
			result.m_error = QStringLiteral(
				"More than one startup mechanism is present; keep only one per install."
			);
		}
		return result;
	}

	bool StartupManager::setEnabled(bool enabled, const QString& appExecutable, QString* error)
	{
		if (!enabled)
		{
			return removeAll(error);
		}
		if (appExecutable.trimmed().isEmpty() || !QFileInfo(appExecutable).isAbsolute())
		{
			if (error)
			{
				*error = QStringLiteral("Startup executable must be an absolute path");
			}
			return false;
		}
		if (!removeAll(error))
		{
			return false;
		}
		const Mechanism selected = mechanism();
		const QString command = startupCommand(appExecutable);
		if (selected == Mechanism::WindowsRunKey)
		{
#ifdef Q_OS_WIN
			if (m_testRoot.isEmpty())
			{
				QSettings settings(
					QStringLiteral(
						"HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"
					),
					QSettings::NativeFormat
				);
				settings.setValue(QString::fromLatin1(c_runValue), command);
				settings.sync();
				if (settings.status() != QSettings::NoError)
				{
					if (error)
					{
						*error =
							QStringLiteral("Cannot update current-user startup registry entry");
					}
					return false;
				}
				return true;
			}
#endif
			return writeAtomically(
				windowsEntryPath(), (command + QLatin1Char('\n')).toUtf8(), error
			);
		}
		if (selected == Mechanism::SystemdUserUnit)
		{
			const QString unit = QStringLiteral("[Unit]\n"
												"Description=Playtest Deck tray\n"
												"PartOf=graphical-session.target\n"
												"After=graphical-session.target\n"
												"\n"
												"[Service]\n"
												"Type=simple\n"
												"ExecStart=%1\n"
												"Restart=on-failure\n"
												"\n"
												"[Install]\n"
												"WantedBy=graphical-session.target\n")
									 .arg(command);
			if (!writeAtomically(systemdUnitPath(), unit.toUtf8(), error))
			{
				return false;
			}
			const QString wants = systemdWantsPath();
			QDir().mkpath(QFileInfo(wants).absolutePath());
			if (!QFile::link(systemdUnitPath(), wants))
			{
				if (!writeAtomically(wants, systemdUnitPath().toUtf8(), error))
				{
					return false;
				}
			}
			return true;
		}
		const QString desktop = QStringLiteral("[Desktop Entry]\n"
											   "Type=Application\n"
											   "Name=Playtest Deck\n"
											   "Exec=%1\n"
											   "X-GNOME-Autostart-enabled=true\n")
									.arg(command);
		return writeAtomically(xdgAutostartPath(), desktop.toUtf8(), error);
	}
} // namespace deck
