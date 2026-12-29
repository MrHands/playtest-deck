#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QLocalSocket>
#include <QUuid>

#include "localcommandclient.hpp"
#include "localcommandserver.hpp"

namespace deck
{
	namespace
	{
		constexpr int c_protocolVersion = 1;
		constexpr int c_maxLineBytes = 64 * 1024;

		QJsonObject clientError(const QString& id, const QString& message)
		{
			QJsonObject response;
			response.insert(QStringLiteral("v"), c_protocolVersion);
			if (!id.isEmpty())
			{
				response.insert(QStringLiteral("id"), id);
			}
			response.insert(QStringLiteral("accepted"), false);
			response.insert(QStringLiteral("error"), message);
			return response;
		}
	} // namespace

	LocalCommandClient::LocalCommandClient(QObject* parent) : QObject(parent)
	{
		m_endpointName = LocalCommandServer::defaultEndpointName();
	}

	void LocalCommandClient::setEndpointName(const QString& name)
	{
		m_endpointName = name;
	}

	QString LocalCommandClient::endpointName() const
	{
		return m_endpointName;
	}

	QString LocalCommandClient::lastError() const
	{
		return m_lastError;
	}

	QJsonObject LocalCommandClient::sendRequest(const QJsonObject& request, int timeoutMs)
	{
		m_lastError.clear();
		QJsonObject payload = request;
		if (!payload.contains(QLatin1String("v")))
		{
			payload.insert(QStringLiteral("v"), c_protocolVersion);
		}
		QString id = payload.value(QLatin1String("id")).toString();
		if (id.isEmpty())
		{
			id = QUuid::createUuid().toString(QUuid::WithoutBraces);
			payload.insert(QStringLiteral("id"), id);
		}
		const QByteArray bytes = QJsonDocument(payload).toJson(QJsonDocument::Compact) + '\n';
		if (bytes.size() > c_maxLineBytes)
		{
			m_lastError = QStringLiteral("Request is too large");
			return clientError(id, m_lastError);
		}
		QLocalSocket socket;
		QElapsedTimer timer;
		timer.start();
		socket.connectToServer(m_endpointName);
		while (socket.state() != QLocalSocket::ConnectedState && timer.elapsed() < timeoutMs)
		{
			QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 10);
			const int remaining = timeoutMs - static_cast<int>(timer.elapsed());
			if (remaining <= 0)
			{
				break;
			}
			socket.waitForConnected(qMin(remaining, 50));
			if (socket.state() == QLocalSocket::UnconnectedState &&
				socket.error() != QLocalSocket::UnknownSocketError)
			{
				break;
			}
		}
		if (socket.state() != QLocalSocket::ConnectedState)
		{
			m_lastError = socket.errorString();
			return clientError(id, m_lastError);
		}
		if (socket.write(bytes) != bytes.size())
		{
			m_lastError = QStringLiteral("Could not send request");
			socket.abort();
			return clientError(id, m_lastError);
		}
		socket.flush();
		QByteArray responseBuffer;
		while (!responseBuffer.contains('\n'))
		{
			const int remaining = timeoutMs - static_cast<int>(timer.elapsed());
			if (remaining <= 0)
			{
				m_lastError = QStringLiteral("Request timed out");
				socket.abort();
				return clientError(id, m_lastError);
			}
			QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 10);
			responseBuffer.append(socket.readAll());
			if (responseBuffer.contains('\n'))
			{
				break;
			}
			socket.waitForReadyRead(qMin(remaining, 25));
			responseBuffer.append(socket.readAll());
			if (responseBuffer.size() > c_maxLineBytes && !responseBuffer.contains('\n'))
			{
				m_lastError = QStringLiteral("Response is too large");
				socket.abort();
				return clientError(id, m_lastError);
			}
			if (socket.state() == QLocalSocket::UnconnectedState && !responseBuffer.contains('\n'))
			{
				m_lastError = socket.errorString().isEmpty()
					? QStringLiteral("Connection closed without a response")
					: socket.errorString();
				socket.abort();
				return clientError(id, m_lastError);
			}
		}
		const int newline = responseBuffer.indexOf('\n');
		const QByteArray line = responseBuffer.left(newline);
		socket.disconnectFromServer();
		QJsonParseError parseError;
		const QJsonDocument document = QJsonDocument::fromJson(line, &parseError);
		if (parseError.error != QJsonParseError::NoError || !document.isObject())
		{
			m_lastError = QStringLiteral("Invalid response from owner");
			return clientError(id, m_lastError);
		}
		return document.object();
	}

	bool LocalCommandClient::activate(int timeoutMs)
	{
		QJsonObject request;
		request.insert(QStringLiteral("command"), QStringLiteral("activate"));
		const QJsonObject response = sendRequest(request, timeoutMs);
		return response.value(QLatin1String("accepted")).toBool();
	}
} // namespace deck
