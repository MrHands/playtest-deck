#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>

#include "observation.hpp"

class QProcess;
class QTimer;

namespace deck
{
	struct WorkerOptions
	{
		QString m_python;
		QString m_scriptPath;
		QString m_model = QStringLiteral("small");
		QString m_device = QStringLiteral("cpu");
		QString m_computeType = QStringLiteral("int8");
		int m_cpuThreads = 4;
		QString m_language = QStringLiteral("auto");
		int m_timeoutMs = 30 * 60 * 1000;
	};

	class WorkerAdapter : public QObject
	{
		Q_OBJECT
	public:
		explicit WorkerAdapter(QObject* parent = nullptr);
		~WorkerAdapter() override;

		static QString
		resolveScriptPath(const QString& applicationDirectory, const QString& workingDirectory);
		static QStringList workerArguments(
			const WorkerOptions& options,
			const QString& mode = QString(),
			const QString& fixturePath = QString(),
			const QString& expectedText = QString()
		);
		static QStringList runtimeArguments(
			const WorkerOptions& options,
			const QString& mode,
			const QString& fixturePath = QString()
		);
		void setOptions(const WorkerOptions& options);
		const WorkerOptions& options() const;
		bool isBusy() const;
		bool isProcessRunning() const;
		void transcribe(
			const QString& requestId,
			const QString& audioPath,
			const QString& prompt,
			std::function<void(const TranscriptResult&, const QString& error)> callback
		);
		void cancel();
		void close();

	signals:
		void workerError(const QString& message);

	private:
		void ensureProcess();
		void flushPendingRequest();
		void onStandardOutput();
		void processLine(const QByteArray& line);
		void finishRequest(const TranscriptResult& result, const QString& error, bool killProcess);
		void discardProcess();
		QStringList arguments() const;

		WorkerOptions m_options;
		QProcess* m_process = nullptr;
		QTimer* m_timeout = nullptr;
		QByteArray m_stdoutBuffer;
		QByteArray m_stderrTail;
		QByteArray m_pendingRequestLine;
		QString m_requestId;
		std::function<void(const TranscriptResult&, const QString& error)> m_callback;
	};
} // namespace deck
