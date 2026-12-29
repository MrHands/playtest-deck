#pragma once

#include <QObject>
#include <QString>
#include <functional>

#include "observation.hpp"

class QProcess;
class QTimer;

namespace deck
{
	class GitMetadataProvider : public QObject
	{
		Q_OBJECT
	public:
		explicit GitMetadataProvider(QObject* parent = nullptr);
		~GitMetadataProvider() override;

		void setExecutable(const QString& executable);
		void setTimeoutMs(int timeoutMs);
		void snapshot(const QString& repo, std::function<void(const GitSnapshotResult&)> callback);

	signals:
		void snapshotCompleted(const deck::GitSnapshotResult& result);

	private:
		struct Request;
		void runHead(Request* request);
		void runStatus(Request* request);
		void finish(Request* request, const GitSnapshotResult& result);
		void cleanup(Request* request);

		QString m_executable = QStringLiteral("git");
		int m_timeoutMs = 2000;
	};
} // namespace deck
