#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdio>

#include "commandline.hpp"
#include "localcommandclient.hpp"

int main(int argc, char** argv)
{
	QCoreApplication app(argc, argv);
	QCoreApplication::setApplicationName(QStringLiteral("playtest-deck-cli"));
	QStringList arguments = app.arguments();
	if (!arguments.isEmpty())
	{
		arguments.removeFirst();
	}
	if (arguments.contains(QStringLiteral("--help")) || arguments.contains(QStringLiteral("-h")))
	{
		std::fputs(qPrintable(deck::CommandLine::usage()), stdout);
		return 0;
	}
	const deck::ParsedCommandLine parsed = deck::CommandLine::parse(arguments);
	if (!parsed.m_valid)
	{
		std::fprintf(stderr, "%s\n", qPrintable(parsed.m_error));
		if (parsed.m_exitCode == 2)
		{
			std::fputs(qPrintable(deck::CommandLine::usage()), stderr);
		}
		return parsed.m_exitCode == 0 ? 2 : parsed.m_exitCode;
	}
	deck::LocalCommandClient client;
	const QString endpoint = qEnvironmentVariable("PLAYTEST_DECK_ENDPOINT");
	if (!endpoint.isEmpty())
	{
		client.setEndpointName(endpoint);
	}
	const QJsonObject response = client.sendRequest(parsed.m_request, 10000);
	const QByteArray output = QJsonDocument(response).toJson(QJsonDocument::Indented);
	std::fwrite(output.constData(), 1, static_cast<size_t>(output.size()), stdout);
	if (!response.value(QLatin1String("accepted")).toBool())
	{
		const QString error = response.value(QLatin1String("error")).toString();
		if (!error.isEmpty())
		{
			std::fprintf(stderr, "%s\n", qPrintable(error));
		}
		return 1;
	}
	return 0;
}
