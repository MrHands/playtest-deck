#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace deck
{
	struct ParsedCommandLine
	{
		bool m_valid = false;
		int m_exitCode = 0;
		QString m_error;
		QJsonObject m_request;
	};

	class CommandLine
	{
	public:
		static ParsedCommandLine parse(const QStringList& arguments);
		static QString usage();
		static QJsonObject requestForCommand(
			const QString& command, const QJsonObject& fields = {}, const QString& requestId = {}
		);
	};
} // namespace deck
