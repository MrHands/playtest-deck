#include "commandline.hpp"

namespace deck
{
	namespace
	{
		bool isKnownCommand(const QString& command)
		{
			static const QStringList s_commands{
				QStringLiteral("show"),
				QStringLiteral("hide"),
				QStringLiteral("start"),
				QStringLiteral("dictate"),
				QStringLiteral("positive"),
				QStringLiteral("screenshot"),
				QStringLiteral("draw"),
				QStringLiteral("bookmark"),
				QStringLiteral("bug"),
				QStringLiteral("end"),
				QStringLiteral("status"),
				QStringLiteral("report"),
				QStringLiteral("retry"),
				QStringLiteral("retry-save"),
				QStringLiteral("stop-dictation"),
				QStringLiteral("save-bug-draft"),
				QStringLiteral("save-bug"),
				QStringLiteral("discard-bug-draft")
			};
			return s_commands.contains(command);
		}

		bool needsProject(const QString& command)
		{
			return command == QStringLiteral("start") || command == QStringLiteral("retry");
		}
	} // namespace

	QString CommandLine::usage()
	{
		return QStringLiteral(
			"Usage: playtest-deck-cli [--request-id ID] [--endpoint NAME] COMMAND [ARGS]\n"
			"Commands:\n"
			"  show | hide | status\n"
			"  start PROJECT          (alias: start-PROJECT)\n"
			"  dictate [--draft ID] [--field FIELD] [--position N]\n"
			"  stop-dictation [--draft ID]\n"
			"  positive               (alias: love)\n"
			"  screenshot             (alias: capture)\n"
			"  draw | bookmark | bug\n"
			"  save-bug | save-bug-draft [--draft ID] | discard-bug-draft [--draft ID]\n"
			"  end                    (alias: end-test)\n"
			"  report\n"
			"  retry PROJECT SESSION ENTRY\n"
			"  retry-save\n"
		);
	}

	QJsonObject CommandLine::requestForCommand(
		const QString& command, const QJsonObject& fields, const QString& requestId
	)
	{
		QJsonObject request = fields;
		request.insert(QStringLiteral("command"), command);
		if (!requestId.isEmpty())
		{
			request.insert(QStringLiteral("id"), requestId);
		}
		return request;
	}

	ParsedCommandLine CommandLine::parse(const QStringList& arguments)
	{
		ParsedCommandLine result;
		QStringList args = arguments;
		QString requestId;
		QString endpoint;
		while (!args.isEmpty())
		{
			const QString& first = args.first();
			if (first == QStringLiteral("--request-id"))
			{
				if (args.size() < 2)
				{
					result.m_error = QStringLiteral("--request-id requires a value");
					result.m_exitCode = 2;
					return result;
				}
				requestId = args.at(1);
				args.removeFirst();
				args.removeFirst();
				continue;
			}
			if (first == QStringLiteral("--endpoint"))
			{
				if (args.size() < 2)
				{
					result.m_error = QStringLiteral("--endpoint requires a value");
					result.m_exitCode = 2;
					return result;
				}
				endpoint = args.at(1);
				args.removeFirst();
				args.removeFirst();
				continue;
			}
			break;
		}
		if (!endpoint.isEmpty())
		{
			qputenv("PLAYTEST_DECK_ENDPOINT", endpoint.toUtf8());
		}
		if (args.isEmpty())
		{
			result.m_error = QStringLiteral("A command is required");
			result.m_exitCode = 2;
			return result;
		}
		QString command = args.takeFirst();
		QJsonObject fields;
		if (command.startsWith(QStringLiteral("start-")) && command.size() > 6)
		{
			fields.insert(QStringLiteral("project"), command.mid(6));
			command = QStringLiteral("start");
		}
		else if (command == QStringLiteral("capture"))
		{
			command = QStringLiteral("screenshot");
		}
		else if (command == QStringLiteral("love"))
		{
			command = QStringLiteral("positive");
		}
		else if (command == QStringLiteral("end-test"))
		{
			command = QStringLiteral("end");
		}
		if (!isKnownCommand(command))
		{
			result.m_error = QStringLiteral("Unknown command: ") + command;
			result.m_exitCode = 2;
			return result;
		}
		if (command == QStringLiteral("start"))
		{
			if (!fields.contains(QStringLiteral("project")))
			{
				if (args.isEmpty())
				{
					result.m_error = QStringLiteral("Project is required for start");
					result.m_exitCode = 2;
					return result;
				}
				fields.insert(QStringLiteral("project"), args.takeFirst());
			}
			if (!args.isEmpty())
			{
				result.m_error = QStringLiteral("Unexpected argument: ") + args.first();
				result.m_exitCode = 2;
				return result;
			}
		}
		else if (command == QStringLiteral("retry"))
		{
			if (args.size() < 3)
			{
				result.m_error = QStringLiteral("retry requires PROJECT SESSION ENTRY");
				result.m_exitCode = 2;
				return result;
			}
			fields.insert(QStringLiteral("project"), args.takeFirst());
			fields.insert(QStringLiteral("sessionId"), args.takeFirst());
			fields.insert(QStringLiteral("observationId"), args.takeFirst());
			if (!args.isEmpty())
			{
				result.m_error = QStringLiteral("Unexpected argument: ") + args.first();
				result.m_exitCode = 2;
				return result;
			}
		}
		else
		{
			while (!args.isEmpty())
			{
				const QString option = args.takeFirst();
				if (!args.isEmpty() &&
					(option == QStringLiteral("--draft") || option == QStringLiteral("--field") ||
					 option == QStringLiteral("--position") ||
					 option == QStringLiteral("--project")))
				{
					const QString value = args.takeFirst();
					if (option == QStringLiteral("--draft"))
					{
						fields.insert(QStringLiteral("draftId"), value);
					}
					else if (option == QStringLiteral("--field"))
					{
						fields.insert(QStringLiteral("fieldId"), value);
					}
					else if (option == QStringLiteral("--project"))
					{
						fields.insert(QStringLiteral("project"), value);
					}
					else
					{
						bool ok = false;
						const int position = value.toInt(&ok);
						if (!ok || position < 0)
						{
							result.m_error =
								QStringLiteral("--position must be a non-negative integer");
							result.m_exitCode = 2;
							return result;
						}
						fields.insert(QStringLiteral("insertionPosition"), position);
					}
				}
				else
				{
					result.m_error = QStringLiteral("Unexpected argument: ") + option;
					result.m_exitCode = 2;
					return result;
				}
			}
			if (needsProject(command) && !fields.contains(QStringLiteral("project")))
			{
				result.m_error = QStringLiteral("Project is required");
				result.m_exitCode = 2;
				return result;
			}
		}
		result.m_valid = true;
		result.m_request = requestForCommand(command, fields, requestId);
		return result;
	}
} // namespace deck
