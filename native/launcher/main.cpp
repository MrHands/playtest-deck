#include <QCoreApplication>
#include <QJsonObject>

#include "commandline.hpp"
#include "localcommandclient.hpp"

int main(int argc, char** argv)
{
	QCoreApplication app(argc, argv);
	QStringList arguments = app.arguments();
	if (!arguments.isEmpty())
	{
		arguments.removeFirst();
	}
	const deck::ParsedCommandLine parsed = deck::CommandLine::parse(arguments);
	if (!parsed.m_valid)
	{
		return parsed.m_exitCode == 0 ? 2 : parsed.m_exitCode;
	}
	deck::LocalCommandClient client;
	const QString endpoint = qEnvironmentVariable("PLAYTEST_DECK_ENDPOINT");
	if (!endpoint.isEmpty())
	{
		client.setEndpointName(endpoint);
	}
	const QJsonObject response = client.sendRequest(parsed.m_request, 10000);
	return response.value(QLatin1String("accepted")).toBool() ? 0 : 1;
}
