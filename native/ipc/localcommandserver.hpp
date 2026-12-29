#pragma once

#include <QHash>
#include <QJsonObject>
#include <QLocalServer>
#include <QObject>
#include <QQueue>
#include <QString>
#include <functional>

class QLocalSocket;

namespace deck
{
	class LocalCommandServer : public QObject
	{
		Q_OBJECT
	public:
		using CommandHandler = std::function<QJsonObject(const QJsonObject& request)>;

		explicit LocalCommandServer(QObject* parent = nullptr);
		~LocalCommandServer() override;

		static QString defaultEndpointName();

		void setEndpointName(const QString& name);
		QString endpointName() const;
		bool listen(QString* error = nullptr);
		void close();
		bool isListening() const;
		void setHandler(CommandHandler handler);
		void setMaxLineBytes(int bytes);
		void setMaxQueuedRequests(int count);
		void setTimeoutMs(int ms);
		int responseCacheSize() const;

	signals:
		void activated();
		void commandExecuted(const QString& requestId, bool accepted);

	private slots:
		void onNewConnection();

	private:
		QJsonObject
		processRequest(const QJsonObject& request, const QByteArray& rawLine, bool& cached);
		QJsonObject applyRequest(const QJsonObject& request);
		void sendResponse(QLocalSocket* socket, const QJsonObject& response);
		void writeError(QLocalSocket* socket, const QString& id, const QString& message);
		void cacheResponse(const QString& requestId, const QJsonObject& response);

		QLocalServer m_server;
		QString m_endpointName;
		CommandHandler m_handler;
		QHash<QLocalSocket*, QByteArray> m_buffers;
		QHash<QString, QJsonObject> m_cache;
		QQueue<QString> m_cacheOrder;
		int m_maxLineBytes = 64 * 1024;
		int m_maxQueuedRequests = 64;
		int m_timeoutMs = 5000;
		int m_queuedRequests = 0;
		bool m_listening = false;
	};
} // namespace deck
