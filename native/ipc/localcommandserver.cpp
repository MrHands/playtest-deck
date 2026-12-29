#include <QCryptographicHash>
#include <QDir>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QLocalSocket>
#include <QTimer>
#include <QUuid>
#include <cstdio>

#include "localcommandclient.hpp"
#include "localcommandserver.hpp"

namespace deck
{
	namespace
	{
		constexpr int c_protocolVersion = 1;
		constexpr int c_maxRequestIdLength = 128;
		constexpr int c_cacheLimit = 256;

		QString sanitizedUser()
		{
			QString user = qEnvironmentVariable("USERNAME");
			if (user.isEmpty())
			{
				user = qEnvironmentVariable("USER");
			}
			if (user.isEmpty())
			{
				user = QStringLiteral("user");
			}
			QString clean;
			for (const QChar character : user)
			{
				if (character.isLetterOrNumber() || character == QLatin1Char('-') ||
					character == QLatin1Char('_'))
				{
					clean.append(character);
				}
			}
			return clean.isEmpty() ? QStringLiteral("user") : clean.toLower();
		}

		bool isAllowedKey(const QString& key)
		{
			static const QStringList s_allowed{
				QStringLiteral("v"),
				QStringLiteral("id"),
				QStringLiteral("command"),
				QStringLiteral("project"),
				QStringLiteral("kind"),
				QStringLiteral("sessionId"),
				QStringLiteral("observationId"),
				QStringLiteral("draftId"),
				QStringLiteral("fieldId"),
				QStringLiteral("insertionPosition"),
				QStringLiteral("text")
			};
			return s_allowed.contains(key);
		}

		bool isValidRequestId(const QString& id)
		{
			return !id.isEmpty() && id.size() <= c_maxRequestIdLength;
		}

		QJsonObject errorResponse(const QString& id, const QString& message)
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

	LocalCommandServer::LocalCommandServer(QObject* parent) : QObject(parent)
	{
		m_endpointName = defaultEndpointName();
		connect(
			&m_server, &QLocalServer::newConnection, this, &LocalCommandServer::onNewConnection
		);
	}

	LocalCommandServer::~LocalCommandServer()
	{
		close();
	}

	QString LocalCommandServer::defaultEndpointName()
	{
		const QByteArray digest =
			QCryptographicHash::hash(QDir::homePath().toUtf8(), QCryptographicHash::Sha256)
				.toHex()
				.left(8);
		return QStringLiteral("playtest-deck-") + sanitizedUser() + QLatin1Char('-') +
			QString::fromLatin1(digest);
	}

	void LocalCommandServer::setEndpointName(const QString& name)
	{
		m_endpointName = name;
	}

	QString LocalCommandServer::endpointName() const
	{
		return m_endpointName;
	}

	bool LocalCommandServer::listen(QString* error)
	{
		if (m_listening)
		{
			return true;
		}
		if (m_endpointName.isEmpty())
		{
			if (error)
			{
				*error = QStringLiteral("Local endpoint name is empty");
			}
			return false;
		}
		{
			QLocalSocket probe;
			probe.connectToServer(m_endpointName);
			if (probe.waitForConnected(100))
			{
				probe.disconnectFromServer();
				if (error)
				{
					*error = QStringLiteral("A live Playtest Deck owner is already running");
				}
				return false;
			}
		}
#ifndef Q_OS_WIN
		m_server.setSocketOptions(QLocalServer::UserAccessOption);
#endif
		if (!m_server.listen(m_endpointName))
		{
			if (m_server.serverError() == QAbstractSocket::AddressInUseError)
			{
				QLocalSocket probe;
				probe.connectToServer(m_endpointName);
				const bool live = probe.waitForConnected(300);
				if (live)
				{
					probe.disconnectFromServer();
					if (error)
					{
						*error = QStringLiteral("A live Playtest Deck owner is already running");
					}
					return false;
				}
#ifndef Q_OS_WIN
				QLocalServer::removeServer(m_endpointName);
				if (m_server.listen(m_endpointName))
				{
					m_listening = true;
					return true;
				}
#endif
			}
			if (error)
			{
				*error = m_server.errorString();
			}
			return false;
		}
		m_listening = true;
		return true;
	}

	void LocalCommandServer::close()
	{
		if (!m_listening)
		{
			return;
		}
		m_server.close();
#ifndef Q_OS_WIN
		QLocalServer::removeServer(m_endpointName);
#endif
		m_listening = false;
		m_buffers.clear();
		m_queuedRequests = 0;
	}

	bool LocalCommandServer::isListening() const
	{
		return m_listening;
	}

	void LocalCommandServer::setHandler(CommandHandler handler)
	{
		m_handler = std::move(handler);
	}

	void LocalCommandServer::setMaxLineBytes(int bytes)
	{
		m_maxLineBytes = qMax(128, bytes);
	}

	void LocalCommandServer::setMaxQueuedRequests(int count)
	{
		m_maxQueuedRequests = qMax(1, count);
	}

	void LocalCommandServer::setTimeoutMs(int ms)
	{
		m_timeoutMs = qMax(1, ms);
	}

	int LocalCommandServer::responseCacheSize() const
	{
		return m_cache.size();
	}

	void LocalCommandServer::onNewConnection()
	{
		while (QLocalSocket* socket = m_server.nextPendingConnection())
		{
			m_buffers.insert(socket, QByteArray());
			connect(
				socket,
				&QLocalSocket::readyRead,
				this,
				[this, socket]
				{
					if (!m_buffers.contains(socket))
					{
						return;
					}
					QByteArray& buffer = m_buffers[socket];
					buffer.append(socket->readAll());
					if (buffer.size() > m_maxLineBytes && !buffer.contains('\n'))
					{
						writeError(socket, QString(), QStringLiteral("Request line is too large"));
						socket->disconnectFromServer();
						return;
					}
					while (buffer.contains('\n'))
					{
						const int newline = buffer.indexOf('\n');
						QByteArray line = buffer.left(newline);
						buffer.remove(0, newline + 1);
						if (line.endsWith('\r'))
						{
							line.chop(1);
						}
						if (line.size() > m_maxLineBytes)
						{
							writeError(
								socket, QString(), QStringLiteral("Request line is too large")
							);
							socket->disconnectFromServer();
							return;
						}
						if (m_queuedRequests >= m_maxQueuedRequests)
						{
							writeError(socket, QString(), QStringLiteral("Request queue is full"));
							continue;
						}
						++m_queuedRequests;
						bool cached = false;
						const QJsonObject response = processRequest(QJsonObject(), line, cached);
						--m_queuedRequests;
						sendResponse(socket, response);
					}
				}
			);
			connect(
				socket,
				&QLocalSocket::disconnected,
				this,
				[this, socket]
				{
					m_buffers.remove(socket);
					socket->deleteLater();
				}
			);
			QTimer::singleShot(
				m_timeoutMs,
				socket,
				[this, socket]
				{
					if (m_buffers.contains(socket) && !m_buffers.value(socket).isEmpty())
					{
						writeError(socket, QString(), QStringLiteral("Request timed out"));
						socket->disconnectFromServer();
					}
				}
			);
		}
	}

	QJsonObject
	LocalCommandServer::processRequest(const QJsonObject&, const QByteArray& rawLine, bool& cached)
	{
		cached = false;
		QJsonParseError parseError;
		const QJsonDocument document = QJsonDocument::fromJson(rawLine, &parseError);
		if (parseError.error != QJsonParseError::NoError || !document.isObject())
		{
			return errorResponse(QString(), QStringLiteral("Expected a JSON object"));
		}
		const QJsonObject request = document.object();
		const QJsonValue version = request.value(QLatin1String("v"));
		const QString id = request.value(QLatin1String("id")).toString();
		if (!version.isDouble() || version.toInt() != c_protocolVersion)
		{
			return errorResponse(id, QStringLiteral("Unsupported protocol version"));
		}
		if (!isValidRequestId(id))
		{
			return errorResponse(QString(), QStringLiteral("A valid request id is required"));
		}
		for (auto it = request.constBegin(); it != request.constEnd(); ++it)
		{
			if (!isAllowedKey(it.key()))
			{
				return errorResponse(id, QStringLiteral("Unsupported request field: ") + it.key());
			}
		}
		if (request.value(QLatin1String("command")).toString().isEmpty())
		{
			return errorResponse(id, QStringLiteral("command is required"));
		}
		if (m_cache.contains(id))
		{
			cached = true;
			QJsonObject response = m_cache.value(id);
			response.insert(QStringLiteral("stale"), true);
			return response;
		}
		const QJsonObject response = applyRequest(request);
		cacheResponse(id, response);
		emit commandExecuted(id, response.value(QLatin1String("accepted")).toBool());
		return response;
	}

	QJsonObject LocalCommandServer::applyRequest(const QJsonObject& request)
	{
		const QString id = request.value(QLatin1String("id")).toString();
		const QString command = request.value(QLatin1String("command")).toString();
		if (command == QStringLiteral("activate"))
		{
			emit activated();
			QJsonObject response;
			response.insert(QStringLiteral("v"), c_protocolVersion);
			response.insert(QStringLiteral("id"), id);
			response.insert(QStringLiteral("accepted"), true);
			response.insert(QStringLiteral("action"), QStringLiteral("activated"));
			return response;
		}
		if (!m_handler)
		{
			return errorResponse(id, QStringLiteral("No command handler is available"));
		}
		QJsonObject response = m_handler(request);
		response.insert(QStringLiteral("v"), c_protocolVersion);
		if (!response.contains(QLatin1String("id")))
		{
			response.insert(QStringLiteral("id"), id);
		}
		return response;
	}

	void LocalCommandServer::cacheResponse(const QString& requestId, const QJsonObject& response)
	{
		m_cache.insert(requestId, response);
		m_cacheOrder.enqueue(requestId);
		while (m_cacheOrder.size() > c_cacheLimit)
		{
			const QString oldest = m_cacheOrder.dequeue();
			m_cache.remove(oldest);
		}
	}

	void LocalCommandServer::sendResponse(QLocalSocket* socket, const QJsonObject& response)
	{
		if (!socket || socket->state() != QLocalSocket::ConnectedState)
		{
			return;
		}
		const QByteArray bytes = QJsonDocument(response).toJson(QJsonDocument::Compact) + '\n';
		socket->write(bytes);
		socket->flush();
	}

	void
	LocalCommandServer::writeError(QLocalSocket* socket, const QString& id, const QString& message)
	{
		sendResponse(socket, errorResponse(id, message));
	}
} // namespace deck
