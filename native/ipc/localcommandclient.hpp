#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>

namespace deck
{
	class LocalCommandClient : public QObject
	{
		Q_OBJECT
	public:
		explicit LocalCommandClient(QObject* parent = nullptr);

		void setEndpointName(const QString& name);
		QString endpointName() const;
		QString lastError() const;
		QJsonObject sendRequest(const QJsonObject& request, int timeoutMs = 5000);
		bool activate(int timeoutMs = 5000);

	private:
		QString m_endpointName;
		QString m_lastError;
	};
} // namespace deck
