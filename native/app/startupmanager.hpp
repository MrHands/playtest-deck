#pragma once

#include <QString>

namespace deck
{
	class StartupManager
	{
	public:
		enum class Mechanism
		{
			WindowsRunKey,
			SystemdUserUnit,
			XdgAutostart
		};

		struct Status
		{
			bool m_enabled = false;
			bool m_conflict = false;
			QString m_mechanism;
			QString m_location;
			QString m_error;
		};

		StartupManager();

		void setTestRoot(const QString& root);
		void setMechanism(Mechanism mechanism);
		Mechanism mechanism() const;
		Mechanism preferredMechanism() const;
		Status status(const QString& appExecutable) const;
		bool setEnabled(bool enabled, const QString& appExecutable, QString* error = nullptr);

	private:
		QString windowsEntryPath() const;
		QString systemdUnitPath() const;
		QString systemdWantsPath() const;
		QString xdgAutostartPath() const;
		QString startupCommand(const QString& appExecutable) const;
		bool removeAll(QString* error);
		bool removeLinuxEntries(QString* error);

		QString m_testRoot;
		bool m_mechanismSet = false;
		Mechanism m_mechanism = Mechanism::XdgAutostart;
	};
} // namespace deck
