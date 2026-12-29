#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include <optional>

#include "../core/sessionstate.hpp"

namespace deck
{
	struct ReadSession
	{
		SessionState m_state;
		QVector<QJsonObject> m_observationsJson;
		int m_schema = 1;
		bool m_readOnly = true;
	};

	class SessionReader
	{
	public:
		static std::optional<ReadSession>
		readSession(const QString& directory, QString* error = nullptr);
		static QVector<ReadSession> readAll(const QString& root, QStringList* skipped = nullptr);
		static bool
		isSafeRelativePath(const QString& sessionDirectory, const QString& relativePath);
	};
} // namespace deck
