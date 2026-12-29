#include <QProcess>
#include <QTimer>

#include "gitmetadataprovider.hpp"

namespace deck
{
	struct GitMetadataProvider::Request
	{
		QString m_repo;
		QString m_head;
		QProcess* m_process = nullptr;
		QTimer* m_timer = nullptr;
		std::function<void(const GitSnapshotResult&)> m_callback;
		bool m_finished = false;
	};

	GitMetadataProvider::GitMetadataProvider(QObject* parent) : QObject(parent)
	{
		qRegisterMetaType<deck::GitSnapshotResult>("deck::GitSnapshotResult");
	}

	GitMetadataProvider::~GitMetadataProvider()
	{
		for (QObject* child : children())
		{
			if (auto* process = qobject_cast<QProcess*>(child))
			{
				process->kill();
				process->waitForFinished(500);
			}
		}
	}

	void GitMetadataProvider::setExecutable(const QString& executable)
	{
		m_executable = executable;
	}

	void GitMetadataProvider::setTimeoutMs(int timeoutMs)
	{
		m_timeoutMs = qMax(1, timeoutMs);
	}

	void GitMetadataProvider::snapshot(
		const QString& repo, std::function<void(const GitSnapshotResult&)> callback
	)
	{
		if (repo.isEmpty())
		{
			GitSnapshotResult result;
			result.m_error = QStringLiteral("No Git repository configured");
			if (callback)
			{
				callback(result);
			}
			emit snapshotCompleted(result);
			return;
		}
		auto* request = new Request;
		request->m_repo = repo;
		request->m_callback = std::move(callback);
		runHead(request);
	}

	void GitMetadataProvider::runHead(Request* request)
	{
		auto* process = new QProcess(this);
		request->m_process = process;
		auto* timer = new QTimer(this);
		timer->setSingleShot(true);
		request->m_timer = timer;
		connect(
			timer,
			&QTimer::timeout,
			this,
			[this, request]
			{
				GitSnapshotResult result;
				result.m_error = QStringLiteral("Git command timed out");
				finish(request, result);
			}
		);
		connect(
			process,
			&QProcess::errorOccurred,
			this,
			[this, request](QProcess::ProcessError error)
			{
				if (error == QProcess::FailedToStart)
				{
					GitSnapshotResult result;
					result.m_error =
						QStringLiteral("Git is unavailable: ") + request->m_process->errorString();
					finish(request, result);
				}
			}
		);
		connect(
			process,
			qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
			this,
			[this, request](int exitCode, QProcess::ExitStatus status)
			{
				Q_UNUSED(status);
				if (request->m_finished)
				{
					return;
				}
				request->m_timer->stop();
				if (exitCode != 0)
				{
					GitSnapshotResult result;
					result.m_error =
						QString::fromUtf8(request->m_process->readAllStandardError()).trimmed();
					if (result.m_error.isEmpty())
					{
						result.m_error = QStringLiteral("Git revision lookup failed");
					}
					finish(request, result);
					return;
				}
				request->m_head =
					QString::fromUtf8(request->m_process->readAllStandardOutput()).trimmed();
				runStatus(request);
			}
		);
		process->start(
			m_executable,
			{QStringLiteral("-C"),
			 request->m_repo,
			 QStringLiteral("rev-parse"),
			 QStringLiteral("HEAD")}
		);
		timer->start(m_timeoutMs);
	}

	void GitMetadataProvider::runStatus(Request* request)
	{
		if (request->m_finished)
		{
			return;
		}
		if (request->m_process)
		{
			request->m_process->disconnect(this);
			request->m_process->deleteLater();
		}
		auto* process = new QProcess(this);
		request->m_process = process;
		connect(
			process,
			&QProcess::errorOccurred,
			this,
			[this, request](QProcess::ProcessError error)
			{
				if (error == QProcess::FailedToStart)
				{
					GitSnapshotResult result;
					result.m_error =
						QStringLiteral("Git is unavailable: ") + request->m_process->errorString();
					finish(request, result);
				}
			}
		);
		connect(
			process,
			qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
			this,
			[this, request](int exitCode, QProcess::ExitStatus status)
			{
				Q_UNUSED(status);
				if (request->m_finished)
				{
					return;
				}
				request->m_timer->stop();
				if (exitCode != 0)
				{
					GitSnapshotResult result;
					result.m_error =
						QString::fromUtf8(request->m_process->readAllStandardError()).trimmed();
					if (result.m_error.isEmpty())
					{
						result.m_error = QStringLiteral("Git status lookup failed");
					}
					finish(request, result);
					return;
				}
				const QByteArray porcelain = request->m_process->readAllStandardOutput();
				GitSnapshotResult result;
				GitSnapshot snapshot;
				snapshot.m_revision = request->m_head;
				snapshot.m_dirty = !porcelain.trimmed().isEmpty();
				result.m_snapshot = snapshot;
				finish(request, result);
			}
		);
		process->start(
			m_executable,
			{QStringLiteral("-C"),
			 request->m_repo,
			 QStringLiteral("status"),
			 QStringLiteral("--porcelain")}
		);
		request->m_timer->start(m_timeoutMs);
	}

	void GitMetadataProvider::finish(Request* request, const GitSnapshotResult& result)
	{
		if (request->m_finished)
		{
			return;
		}
		request->m_finished = true;
		if (request->m_timer)
		{
			request->m_timer->stop();
		}
		if (request->m_process)
		{
			request->m_process->disconnect(this);
			if (request->m_process->state() != QProcess::NotRunning)
			{
				request->m_process->kill();
			}
			request->m_process->deleteLater();
		}
		if (request->m_timer)
		{
			request->m_timer->deleteLater();
		}
		const auto callback = request->m_callback;
		delete request;
		if (callback)
		{
			callback(result);
		}
		emit snapshotCompleted(result);
	}
} // namespace deck
