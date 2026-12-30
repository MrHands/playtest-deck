#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>

#include "../storage/projectstore.hpp"
#include "launchergenerator.hpp"

namespace deck
{
	QVector<LauncherButton> LauncherGenerator::buttons(const QString& project)
	{
		return buttonsForProjects({project});
	}

	QVector<LauncherButton> LauncherGenerator::buttonsForProjects(const QStringList& projects)
	{
		QVector<LauncherButton> result;
		for (const QString& project : projects)
		{
			result.append(
				{QStringLiteral("start-") + project,
				 QStringLiteral("Start session"),
				 QStringLiteral("#baff68"),
				 QStringLiteral("M7 4L20 12 7 20Z"),
				 {QStringLiteral("start"), project}}
			);
		}
		result.append(
			{QStringLiteral("dictate"),
			 QStringLiteral("Record note"),
			 QStringLiteral("#ff839a"),
			 QStringLiteral("M9 6a3 3 0 016 0v6a3 3 0 01-6 0zM5 11a7 7 0 0014 0M12 18v4M9 22h6"),
			 {QStringLiteral("dictate")}}
		);
		result.append(
			{QStringLiteral("capture"),
			 QStringLiteral("Screenshot"),
			 QStringLiteral("#69d9ff"),
			 QStringLiteral("M2 7h5l2-3h6l2 3h5v13H2zM16 13a4 4 0 11-8 0 4 4 0 018 0"),
			 {QStringLiteral("capture")}}
		);
		result.append(
			{QStringLiteral("end-test"),
			 QStringLiteral("End session"),
			 QStringLiteral("#ffc174"),
			 QStringLiteral("M5 5h14v14H5z"),
			 {QStringLiteral("end-test")}}
		);
		result.append(
			{QStringLiteral("bug"),
			 QStringLiteral("Report bug"),
			 QStringLiteral("#ffa16f"),
			 QStringLiteral("M7 8h10v8a5 5 0 01-10 0zM9 8V5h6v3M3 5l4 4m10 0 4-4M2 13h5m10 0h5M3 "
							"21l4-4m10 0 4 4M12 13v8"),
			 {QStringLiteral("bug")}}
		);
		result.append(
			{QStringLiteral("love"),
			 QStringLiteral("Record win"),
			 QStringLiteral("#ff94d8"),
			 QStringLiteral("M12 21L3 12C-2 4 8 0 12 7C16 0 26 4 21 12Z"),
			 {QStringLiteral("love")}}
		);
		result.append(
			{QStringLiteral("bookmark"),
			 QStringLiteral("Bookmark"),
			 QStringLiteral("#c1a0ff"),
			 QStringLiteral("M6 3H18V21L12 16 6 21Z"),
			 {QStringLiteral("bookmark")}}
		);
		result.append(
			{QStringLiteral("report"),
			 QStringLiteral("View report"),
			 QStringLiteral("#97acff"),
			 QStringLiteral("M5 2h10l4 4v16H5zM9 10h6M9 14h6M9 18h4"),
			 {QStringLiteral("report")}}
		);
		return result;
	}

	QString LauncherGenerator::shellQuote(const QString& value)
	{
		QString quoted = QStringLiteral("'");
		for (const QChar character : value)
		{
			if (character == QLatin1Char('\''))
			{
				quoted += QStringLiteral("'\\''");
			}
			else
			{
				quoted.append(character);
			}
		}
		quoted += QLatin1Char('\'');
		return quoted;
	}

	QString LauncherGenerator::buttonsTsv(
		const QVector<LauncherButton>& buttons,
		const QString& cliExecutable,
		const QString& outputDirectory
	)
	{
		QStringList rows;
		rows.append(QStringLiteral("Key\tApp/File\tArguments\tIcon"));
		for (const auto& button : buttons)
		{
			const QString icon =
				QDir(outputDirectory).absoluteFilePath(button.m_key + QStringLiteral(".svg"));
			QStringList arguments;
			for (const QString& argument : button.m_arguments)
			{
				arguments.append(shellQuote(argument));
			}
			rows.append(
				button.m_key + QLatin1Char('\t') + cliExecutable + QLatin1Char('\t') +
				arguments.join(QLatin1Char(' ')) + QLatin1Char('\t') + icon
			);
		}
		return rows.join(QLatin1Char('\n')) + QLatin1Char('\n');
	}

	bool LauncherGenerator::generate(
		const QString& outputDirectory,
		const QString& cliExecutable,
		const QString& project,
		QString* error
	)
	{
		return generate(outputDirectory, cliExecutable, QStringList{project}, error);
	}

	bool LauncherGenerator::generate(
		const QString& outputDirectory,
		const QString& cliExecutable,
		const QStringList& projects,
		QString* error
	)
	{
		if (projects.isEmpty())
		{
			if (error)
			{
				*error = QStringLiteral("No projects configured");
			}
			return false;
		}
		for (const QString& project : projects)
		{
			if (!ProjectStore::validId(project))
			{
				if (error)
				{
					*error = QStringLiteral("Invalid project id");
				}
				return false;
			}
		}
		if (!QDir().mkpath(outputDirectory))
		{
			if (error)
			{
				*error = QStringLiteral("Cannot create launcher output directory");
			}
			return false;
		}
		const QString absoluteCli = QFileInfo(cliExecutable).absoluteFilePath();
		const QVector<LauncherButton> list = buttonsForProjects(projects);
		for (const auto& button : list)
		{
			const QString scriptPath =
				QDir(outputDirectory).absoluteFilePath(button.m_key + QStringLiteral(".sh"));
			QString command = QStringLiteral("#!/bin/sh\nexec ") + shellQuote(absoluteCli);
			for (const QString& argument : button.m_arguments)
			{
				command += QLatin1Char(' ') + shellQuote(argument);
			}
			command += QLatin1Char('\n');
			QSaveFile script(scriptPath);
			if (!script.open(QIODevice::WriteOnly) ||
				script.write(command.toUtf8()) != command.toUtf8().size() || !script.commit())
			{
				if (error)
				{
					*error = script.errorString();
				}
				return false;
			}
#ifndef Q_OS_WIN
			QFile::setPermissions(
				scriptPath,
				QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner |
					QFileDevice::ReadGroup | QFileDevice::ExeGroup | QFileDevice::ReadOther |
					QFileDevice::ExeOther
			);
#endif
			const QString iconPath =
				QDir(outputDirectory).absoluteFilePath(button.m_key + QStringLiteral(".svg"));
			const QString svg =
				QStringLiteral(
					"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"144\" height=\"144\" "
					"viewBox=\"-5 -5 34 34\"><rect x=\"-5\" y=\"-5\" width=\"34\" height=\"34\" "
					"rx=\"5\" "
					"fill=\"#20222e\"/><path d=\"%1\" stroke=\"%2\" fill=\"none\" "
					"stroke-width=\"1.8\" "
					"stroke-linecap=\"round\" stroke-linejoin=\"round\"/></svg>\n"
				)
					.arg(button.m_iconPath, button.m_color);
			QSaveFile icon(iconPath);
			if (!icon.open(QIODevice::WriteOnly) ||
				icon.write(svg.toUtf8()) != svg.toUtf8().size() || !icon.commit())
			{
				if (error)
				{
					*error = icon.errorString();
				}
				return false;
			}
		}
		const QString tsvPath =
			QDir(outputDirectory).absoluteFilePath(QStringLiteral("buttons.tsv"));
		const QString tsv = buttonsTsv(list, absoluteCli, outputDirectory);
		QSaveFile file(tsvPath);
		if (!file.open(QIODevice::WriteOnly) || file.write(tsv.toUtf8()) != tsv.toUtf8().size() ||
			!file.commit())
		{
			if (error)
			{
				*error = file.errorString();
			}
			return false;
		}
		const QString manifestPath =
			QDir(outputDirectory).absoluteFilePath(QStringLiteral(".playtest-deck-launchers.json"));
		QStringList desiredKeys;
		for (const auto& button : list)
		{
			desiredKeys.append(button.m_key);
		}
		QStringList previousKeys;
		{
			QFile existingManifest(manifestPath);
			if (existingManifest.open(QIODevice::ReadOnly))
			{
				const QJsonDocument document = QJsonDocument::fromJson(existingManifest.readAll());
				const QJsonObject object = document.object();
				if (object.value(QLatin1String("format")).toString() ==
					QStringLiteral("playtest-deck-launchers"))
				{
					for (const QJsonValue& value : object.value(QLatin1String("keys")).toArray())
					{
						if (value.isString())
						{
							previousKeys.append(value.toString());
						}
					}
				}
			}
		}
		static const QRegularExpression safeKey(QStringLiteral("^[A-Za-z0-9._-]+$"));
		for (const QString& staleKey : previousKeys)
		{
			if (desiredKeys.contains(staleKey) || !safeKey.match(staleKey).hasMatch() ||
				staleKey.contains(QStringLiteral("..")))
			{
				continue;
			}
			for (const QString& suffix :
				 {QStringLiteral(".sh"), QStringLiteral(".svg"), QStringLiteral(".png")})
			{
				const QString stalePath = QDir(outputDirectory).absoluteFilePath(staleKey + suffix);
				if (QFileInfo::exists(stalePath))
				{
					QFile::remove(stalePath);
				}
			}
		}
		QJsonObject manifest;
		manifest.insert(QStringLiteral("format"), QStringLiteral("playtest-deck-launchers"));
		QJsonArray keys;
		for (const QString& key : desiredKeys)
		{
			keys.append(key);
		}
		manifest.insert(QStringLiteral("keys"), keys);
		QSaveFile manifestFile(manifestPath);
		const QByteArray manifestBytes = QJsonDocument(manifest).toJson(QJsonDocument::Indented);
		if (!manifestFile.open(QIODevice::WriteOnly) ||
			manifestFile.write(manifestBytes) != manifestBytes.size() || !manifestFile.commit())
		{
			if (error)
			{
				*error = manifestFile.errorString();
			}
			return false;
		}
		return true;
	}
} // namespace deck
