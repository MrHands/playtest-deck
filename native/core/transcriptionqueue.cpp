#include <QStringList>

#include "transcriptionqueue.hpp"

namespace deck
{
	TranscriptionQueue::TranscriptionQueue(QObject* parent) : QObject(parent)
	{
	}

	void TranscriptionQueue::setTranscriber(Transcriber transcriber)
	{
		m_transcriber = std::move(transcriber);
	}

	void TranscriptionQueue::setCanceller(Canceller canceller)
	{
		m_canceller = std::move(canceller);
	}

	void TranscriptionQueue::submit(const TranscriptionQueueJob& job)
	{
		if (job.m_jobId.isEmpty() || m_known.contains(job.m_jobId))
		{
			return;
		}
		m_known.insert(job.m_jobId);
		m_queue.enqueue(job);
		processNext();
	}

	void TranscriptionQueue::retry(const TranscriptionQueueJob& job)
	{
		submit(job);
	}

	void TranscriptionQueue::processNext()
	{
		if (m_active || m_queue.isEmpty())
		{
			return;
		}
		m_active = true;
		m_current = m_queue.dequeue();
		const quint64 generation = ++m_generation;
		const QString jobId = m_current.m_jobId;
		emit jobStarted(jobId);
		if (!m_transcriber)
		{
			complete(TranscriptResult{}, QStringLiteral("No transcription service is available"));
			return;
		}
		m_transcriber(
			jobId,
			m_current.m_audioPath,
			m_current.m_prompt,
			[this, generation, jobId](const TranscriptResult& result, const QString& error)
			{
				if (generation != m_generation || !m_active || m_current.m_jobId != jobId)
				{
					return;
				}
				complete(result, error);
			}
		);
	}

	void TranscriptionQueue::complete(const TranscriptResult& result, const QString& error)
	{
		if (!m_active)
		{
			return;
		}
		const QString jobId = m_current.m_jobId;
		m_known.remove(jobId);
		m_active = false;
		m_current = TranscriptionQueueJob{};
		emit jobFinished(jobId, result, error);
		processNext();
	}

	void TranscriptionQueue::cancel(const QString& jobId)
	{
		if (jobId.isEmpty())
		{
			return;
		}
		if (m_active && m_current.m_jobId == jobId)
		{
			++m_generation;
			m_known.remove(jobId);
			m_active = false;
			m_current = TranscriptionQueueJob{};
			if (m_canceller)
			{
				m_canceller();
			}
			emit jobCancelled(jobId);
			processNext();
			return;
		}
		for (int index = 0; index < m_queue.size(); ++index)
		{
			if (m_queue.at(index).m_jobId == jobId)
			{
				m_queue.removeAt(index);
				m_known.remove(jobId);
				emit jobCancelled(jobId);
				return;
			}
		}
	}

	void TranscriptionQueue::cancelAll()
	{
		if (m_active)
		{
			const QString jobId = m_current.m_jobId;
			++m_generation;
			m_known.remove(jobId);
			m_active = false;
			m_current = TranscriptionQueueJob{};
			if (m_canceller)
			{
				m_canceller();
			}
			emit jobCancelled(jobId);
		}
		QStringList queued;
		while (!m_queue.isEmpty())
		{
			const QString jobId = m_queue.dequeue().m_jobId;
			m_known.remove(jobId);
			queued.append(jobId);
		}
		for (const QString& jobId : queued)
		{
			emit jobCancelled(jobId);
		}
	}

	bool TranscriptionQueue::isBusy() const
	{
		return m_active || !m_queue.isEmpty();
	}

	QString TranscriptionQueue::currentJobId() const
	{
		return m_active ? m_current.m_jobId : QString();
	}

	int TranscriptionQueue::pendingCount() const
	{
		return m_queue.size() + (m_active ? 1 : 0);
	}
} // namespace deck
