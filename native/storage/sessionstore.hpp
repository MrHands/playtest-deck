#pragma once

#include <QImage>
#include <QList>
#include <QMap>
#include <QObject>
#include <QString>
#include <functional>

#include "sessionstate.hpp"

class QFutureWatcherBase;
class QLockFile;

namespace deck
{
	class SessionStore : public QObject
	{
		Q_OBJECT
	public:
		using AtomicWriter =
			std::function<bool(const QString& path, const QByteArray& bytes, QString* error)>;

		explicit SessionStore(QObject* parent = nullptr);
		~SessionStore() override;

		bool setOutputDirectory(const QString& directory, QString* error = nullptr);
		QString outputDirectory() const;

		bool acquireWriterLock(QString* error = nullptr);
		void releaseWriterLock();
		bool writerLockHeld() const;

		bool recover(const QString& nowIso, QString* error = nullptr);
		bool saveState(const SessionState& session, QString* error = nullptr);

		void writeImageAsync(
			const QString& absolutePath,
			const QImage& image,
			std::function<void(bool ok, const QString& error)> callback
		);
		void writeBytesAsync(
			const QString& absolutePath,
			const QByteArray& bytes,
			std::function<void(bool ok, const QString& error)> callback
		);
		int pendingWrites() const;
		bool waitForWrites(int timeoutMs = 15000);

		void setAtomicWriter(AtomicWriter writer);
		void setAsyncWriteHook(std::function<void()> hook);

		const QMap<QString, SessionState>& sessions() const;
		SessionState* session(const QString& key);
		const SessionState* session(const QString& key) const;
		void addSession(const SessionState& session);
		void removeSession(const QString& key);
		SessionState* activeSession();
		const SessionState* activeSession() const;
		void setActiveSession(const QString& key);
		SessionState* latestSession();
		const SessionState* latestSession() const;
		void setLatestSession(const QString& key);

		QString createSessionDirectory(
			const QString& project, const QString& localDay, QString* sessionId, QString* error
		);
		QString directoryFor(const SessionState& session) const;
		QString directoryFor(const QString& project, const QString& id) const;
		QString absoluteMediaPath(const SessionState& session, const QString& relative) const;

	signals:
		void sessionChanged(const QString& key);
		void writeFinished(const QString& path, bool ok, const QString& error);

	private:
		QString m_outputDirectory;
		QLockFile* m_lock = nullptr;
		QMap<QString, SessionState> m_sessions;
		QString m_activeKey;
		QString m_latestKey;
		AtomicWriter m_writer;
		std::function<void()> m_asyncWriteHook;
		QList<QFutureWatcherBase*> m_watchers;
	};
} // namespace deck
