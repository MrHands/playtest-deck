#pragma once

#include <QObject>
#include <QQueue>
#include <QSet>
#include <QString>
#include <functional>

#include "observation.hpp"

namespace deck
{
	struct TranscriptionQueueJob
	{
		QString m_jobId;
		QString m_sessionKey;
		QString m_observationId;
		QString m_draftId;
		QString m_takeId;
		QString m_audioPath;
		QString m_prompt;
	};

	class TranscriptionQueue : public QObject
	{
		Q_OBJECT
	public:
		using Transcriber = std::function<void(
			const QString& jobId,
			const QString& audioPath,
			const QString& prompt,
			std::function<void(const TranscriptResult&, const QString& error)> done
		)>;
		using Canceller = std::function<void()>;

		explicit TranscriptionQueue(QObject* parent = nullptr);

		void setTranscriber(Transcriber transcriber);
		void setCanceller(Canceller canceller);
		void submit(const TranscriptionQueueJob& job);
		void retry(const TranscriptionQueueJob& job);
		void cancel(const QString& jobId);
		void cancelAll();
		bool isBusy() const;
		QString currentJobId() const;
		int pendingCount() const;

	signals:
		void jobStarted(const QString& jobId);
		void jobFinished(
			const QString& jobId, const deck::TranscriptResult& result, const QString& error
		);
		void jobCancelled(const QString& jobId);

	private:
		void processNext();
		void complete(const TranscriptResult& result, const QString& error);

		Transcriber m_transcriber;
		Canceller m_canceller;
		QQueue<TranscriptionQueueJob> m_queue;
		QSet<QString> m_known;
		TranscriptionQueueJob m_current;
		quint64 m_generation = 0;
		bool m_active = false;
	};
} // namespace deck
