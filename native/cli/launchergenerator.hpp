#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace deck
{
	struct LauncherButton
	{
		QString m_key;
		QString m_label;
		QString m_color;
		QString m_iconPath;
		QStringList m_arguments;
	};

	class LauncherGenerator
	{
	public:
		static QVector<LauncherButton> buttons(const QString& project);
		static QVector<LauncherButton> buttonsForProjects(const QStringList& projects);
		static QString shellQuote(const QString& value);
		static bool generate(
			const QString& outputDirectory,
			const QString& cliExecutable,
			const QString& project,
			QString* error = nullptr
		);
		static bool generate(
			const QString& outputDirectory,
			const QString& cliExecutable,
			const QStringList& projects,
			QString* error = nullptr
		);
		static QString buttonsTsv(
			const QVector<LauncherButton>& buttons,
			const QString& cliExecutable,
			const QString& outputDirectory
		);
	};
} // namespace deck
