#include <QMetaObject>

#include "captureservice.hpp"

namespace deck
{
	CaptureService::CaptureService(CaptureBackend* backend, QObject* parent)
		: QObject(parent), m_backend(backend)
	{
		m_timeout.setSingleShot(true);
		connect(&m_timeout, &QTimer::timeout, this, &CaptureService::onTimeout);
		m_resolver = [](const CaptureBoundaryConfig& config)
		{
			return resolveCaptureSource(config);
		};
		connect(m_backend, &CaptureBackend::frameReady, this, &CaptureService::onFrame);
		connect(m_backend, &CaptureBackend::failed, this, &CaptureService::onFailed);
		connect(m_backend, &CaptureBackend::sharingChanged, this, &CaptureService::sharingChanged);
	}

	CaptureService::~CaptureService()
	{
		releaseBackend();
	}

	void CaptureService::setSourceChooser(SourceChooser chooser)
	{
		m_chooser = std::move(chooser);
	}

	void CaptureService::setSelectionProvider(SelectionProvider provider)
	{
		m_selectionProvider = std::move(provider);
	}

	void CaptureService::setSourceResolver(SourceResolver resolver)
	{
		m_resolver = std::move(resolver);
	}

	void CaptureService::setCaptureTimeoutMs(int milliseconds)
	{
		m_captureTimeoutMs = qMax(1, milliseconds);
	}

	void CaptureService::handleRequest(const CaptureRequest& request)
	{
		m_queue.enqueue(request);
		startNext();
	}

	void CaptureService::cancel(const QString& jobId)
	{
		if (m_active && m_current.m_jobId == jobId)
		{
			++m_generation;
			m_timeout.stop();
			m_waitingForFrame = false;
			m_waitingForSelection = false;
			m_waitingForSource = false;
			releaseBackend();
			const QString cancelledId = m_current.m_jobId;
			clearActive();
			emit captureCancelled(cancelledId);
			startNext();
			return;
		}
		for (int index = 0; index < m_queue.size(); ++index)
		{
			if (m_queue.at(index).m_jobId == jobId)
			{
				m_queue.removeAt(index);
				emit captureCancelled(jobId);
				return;
			}
		}
	}

	bool CaptureService::isBusy() const
	{
		return m_active || !m_queue.isEmpty();
	}

	QString CaptureService::activeJobId() const
	{
		return m_active ? m_current.m_jobId : QString();
	}

	void CaptureService::clearActive()
	{
		m_active = false;
		m_current = CaptureRequest{};
		m_source = CaptureSourceOption{};
		m_boundary.reset();
		m_interactive = false;
	}

	void CaptureService::releaseBackend()
	{
		if (m_backend && m_backend->isSharing())
		{
			m_backend->stop();
		}
	}

	void CaptureService::startNext()
	{
		if (m_active || m_queue.isEmpty())
		{
			return;
		}
		m_active = true;
		m_current = m_queue.dequeue();
		++m_generation;
		m_waitingForFrame = false;
		m_waitingForSelection = false;
		m_waitingForSource = false;
		m_interactive = false;
		m_boundary.reset();
		m_source = CaptureSourceOption{};
		if (m_current.m_hasBoundary && !m_current.m_interactiveSelection)
		{
			const auto boundary = CaptureBoundary::fromConfig(m_current.m_boundary);
			if (!boundary)
			{
				finishWithError(
					QStringLiteral("Saved capture boundary is invalid. Reselect the source.")
				);
				return;
			}
			const std::optional<CaptureSourceOption> source =
				m_resolver ? m_resolver(m_current.m_boundary) : std::nullopt;
			if (!source)
			{
				finishWithError(
					QStringLiteral("Saved capture source unavailable. Reselect the source.")
				);
				return;
			}
			startWithSource(*source, false, boundary);
			return;
		}
		const QVector<CaptureSourceOption> options = enumerateCaptureSources();
		if (options.isEmpty())
		{
			finishWithError(QStringLiteral("No qualified capture source is available for this host."
			));
			return;
		}
		if (!m_chooser)
		{
			finishWithError(QStringLiteral("No capture source chooser is available."));
			return;
		}
		m_waitingForSource = true;
		const quint64 generation = m_generation;
		m_chooser(
			options,
			[this, generation](std::optional<CaptureSourceOption> source)
			{
				if (generation != m_generation || !m_active || !m_waitingForSource)
				{
					return;
				}
				m_waitingForSource = false;
				if (!source)
				{
					finishCancelled();
					return;
				}
				startWithSource(*source, true, std::nullopt);
			}
		);
	}

	void CaptureService::startWithSource(
		const CaptureSourceOption& source, bool interactive, std::optional<CaptureBoundary> boundary
	)
	{
		m_source = source;
		m_boundary = boundary;
		m_interactive = interactive;
		m_waitingForFrame = true;
		m_timeout.start(m_captureTimeoutMs);
		invokeBackend(source);
	}

	void CaptureService::invokeBackend(const CaptureSourceOption& source)
	{
		switch (source.m_kind)
		{
		case CaptureSourceKind::Screen:
			m_backend->startScreen(source.m_screen);
			break;
		case CaptureSourceKind::Window:
			m_backend->startWindow(source.m_window);
			break;
		case CaptureSourceKind::NativeWindow:
			m_backend->startNative(source.m_nativeId, false);
			break;
		case CaptureSourceKind::NativeDisplay:
			m_backend->startNative(source.m_nativeId, true);
			break;
		}
	}

	void CaptureService::onFrame(const QImage& image, qint64 sourceTimeUs)
	{
		Q_UNUSED(sourceTimeUs);
		if (!m_active || !m_waitingForFrame)
		{
			return;
		}
		m_waitingForFrame = false;
		m_timeout.stop();
		const quint64 generation = m_generation;
		if (m_interactive)
		{
			if (!m_selectionProvider)
			{
				finishWithError(QStringLiteral("No capture selector is available."));
				return;
			}
			const QImage frozen = image;
			const CaptureSourceOption source = m_source;
			const bool allowFullWindow = source.m_kind == CaptureSourceKind::Window ||
				source.m_kind == CaptureSourceKind::NativeWindow;
			m_waitingForSelection = true;
			m_selectionProvider(
				frozen,
				allowFullWindow,
				[this, generation, frozen, source](bool accepted, QRect pixels, bool fullWindow)
				{
					if (generation != m_generation || !m_active || !m_waitingForSelection)
					{
						return;
					}
					m_waitingForSelection = false;
					if (!accepted)
					{
						finishCancelled();
						return;
					}
					if (frozen.isNull())
					{
						finishWithError(QStringLiteral("Capture source produced no image."));
						return;
					}
					QRect selected = pixels;
					if (fullWindow)
					{
						selected = frozen.rect();
					}
					else if (!frozen.rect().contains(selected) || selected.isEmpty())
					{
						finishWithError(QStringLiteral("Selection is outside the selected source.")
						);
						return;
					}
					const auto boundary =
						CaptureBoundary::fromSource(source, frozen.size(), selected, fullWindow);
					if (!boundary)
					{
						finishWithError(QStringLiteral("Selected capture bounds are invalid."));
						return;
					}
					QImage cropped;
					QString error;
					if (!boundary->resolveFrame(frozen, cropped, error))
					{
						finishWithError(error);
						return;
					}
					emit boundarySelected(m_current.m_project, boundary->toConfig());
					finishWithImage(cropped);
				}
			);
			return;
		}
		if (!m_boundary)
		{
			finishWithError(QStringLiteral("Saved capture boundary is invalid."));
			return;
		}
		const CaptureBoundary saved = *m_boundary;
		QImage cropped;
		QString error;
		if (!saved.resolveFrame(image, cropped, error))
		{
			finishWithError(error);
			return;
		}
		if (saved.isFullWindow() && image.size() != saved.pixelSize())
		{
			const auto updated =
				CaptureBoundary::fromSource(m_source, image.size(), image.rect(), true);
			if (updated)
			{
				emit boundarySelected(m_current.m_project, updated->toConfig());
			}
		}
		finishWithImage(cropped);
	}

	void CaptureService::onFailed(const QString& message)
	{
		if (!m_active)
		{
			return;
		}
		if (!m_waitingForFrame && !m_waitingForSelection && !m_waitingForSource)
		{
			return;
		}
		finishWithError(message.isEmpty() ? QStringLiteral("Capture source failed.") : message);
	}

	void CaptureService::onTimeout()
	{
		if (!m_active || !m_waitingForFrame)
		{
			return;
		}
		finishWithError(QStringLiteral(
			"Capture timed out. Permission, source closure or stale stream; no image saved."
		));
	}

	void CaptureService::finishWithImage(const QImage& cropped)
	{
		m_timeout.stop();
		const QString jobId = m_current.m_jobId;
		m_waitingForFrame = false;
		m_waitingForSelection = false;
		m_waitingForSource = false;
		releaseBackend();
		clearActive();
		emit captureCompleted(jobId, cropped, QString());
		startNext();
	}

	void CaptureService::finishWithError(const QString& error)
	{
		m_timeout.stop();
		const QString jobId = m_current.m_jobId;
		m_waitingForFrame = false;
		m_waitingForSelection = false;
		m_waitingForSource = false;
		releaseBackend();
		clearActive();
		emit captureCompleted(jobId, QImage(), error);
		startNext();
	}

	void CaptureService::finishCancelled()
	{
		m_timeout.stop();
		const QString jobId = m_current.m_jobId;
		m_waitingForFrame = false;
		m_waitingForSelection = false;
		m_waitingForSource = false;
		releaseBackend();
		clearActive();
		emit captureCancelled(jobId);
		startNext();
	}
} // namespace deck
