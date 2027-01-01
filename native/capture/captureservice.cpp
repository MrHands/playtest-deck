#include <QMetaObject>
#include <algorithm>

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

	void CaptureService::setConfigurationSourceChooser(ConfigurationSourceChooser chooser)
	{
		m_configurationChooser = std::move(chooser);
	}

	void CaptureService::setSelectionProvider(SelectionProvider provider)
	{
		m_selectionProvider = std::move(provider);
	}

	void CaptureService::setConfigurationSelectionProvider(
		ConfigurationSelectionProvider provider
	)
	{
		m_configurationSelectionProvider = std::move(provider);
	}

	void CaptureService::setSourceResolver(SourceResolver resolver)
	{
		m_resolver = std::move(resolver);
	}

	void CaptureService::setBoundaryCommitter(BoundaryCommitter committer)
	{
		m_boundaryCommitter = std::move(committer);
	}

	void CaptureService::setPreviewWindowHook(PreviewWindowHook hook)
	{
		m_previewWindowHook = std::move(hook);
	}

	void CaptureService::setCaptureTimeoutMs(int milliseconds)
	{
		m_captureTimeoutMs = qMax(1, milliseconds);
	}

	void CaptureService::handleRequest(const CaptureRequest& request)
	{
		QueueEntry entry;
		entry.m_configuration = false;
		entry.m_request = request;
		m_queue.enqueue(entry);
		startNext();
	}

	void CaptureService::configureBoundary(const CaptureConfigurationRequest& request)
	{
		cancelConfiguration();
		CaptureConfigurationRequest configuration = request;
		if (configuration.m_configurationId.isEmpty())
		{
			configuration.m_configurationId =
				QStringLiteral("capture-area-%1").arg(++m_configurationCounter);
		}
		QueueEntry entry;
		entry.m_configuration = true;
		entry.m_configurationRequest = configuration;
		m_queue.enqueue(entry);
		startNext();
	}

	void CaptureService::cancel(const QString& jobId)
	{
		if (m_active && m_configuration &&
			m_configurationRequest.m_configurationId == jobId)
		{
			cancelConfiguration();
			return;
		}
		if (m_active && !m_configuration && m_current.m_jobId == jobId)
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
			if (!m_queue.at(index).m_configuration &&
				m_queue.at(index).m_request.m_jobId == jobId)
			{
				m_queue.removeAt(index);
				emit captureCancelled(jobId);
				return;
			}
			if (m_queue.at(index).m_configuration &&
				m_queue.at(index).m_configurationRequest.m_configurationId == jobId)
			{
				const CaptureConfigurationRequest configuration =
					m_queue.at(index).m_configurationRequest;
				m_queue.removeAt(index);
				emit boundaryConfigurationFinished(
					configuration.m_project,
					configuration.m_configurationId,
					false,
					{},
					QString()
				);
				return;
			}
		}
	}

	void CaptureService::cancelConfiguration()
	{
		bool cancelledActive = false;
		if (m_active && m_configuration)
		{
			cancelledActive = true;
			++m_generation;
			m_timeout.stop();
			const CaptureConfigurationRequest configuration = m_configurationRequest;
			m_waitingForFrame = false;
			m_waitingForSelection = false;
			m_waitingForSource = false;
			releaseBackend();
			clearActive();
			emit boundaryConfigurationFinished(
				configuration.m_project,
				configuration.m_configurationId,
				false,
				{},
				QString()
			);
		}
		for (int index = m_queue.size() - 1; index >= 0; --index)
		{
			if (!m_queue.at(index).m_configuration)
			{
				continue;
			}
			const CaptureConfigurationRequest configuration =
				m_queue.at(index).m_configurationRequest;
			m_queue.removeAt(index);
			emit boundaryConfigurationFinished(
				configuration.m_project,
				configuration.m_configurationId,
				false,
				{},
				QString()
			);
		}
		if (cancelledActive)
		{
			startNext();
		}
	}

	bool CaptureService::isBusy() const
	{
		return m_active || !m_queue.isEmpty();
	}

	bool CaptureService::isConfigurationActive() const
	{
		return m_active && m_configuration;
	}

	QString CaptureService::activeJobId() const
	{
		return m_active && !m_configuration ? m_current.m_jobId : QString();
	}

	QString CaptureService::activeConfigurationId() const
	{
		return m_active && m_configuration ? m_configurationRequest.m_configurationId : QString();
	}

	void CaptureService::clearActive()
	{
		m_active = false;
		m_configuration = false;
		m_current = CaptureRequest{};
		m_configurationRequest = CaptureConfigurationRequest{};
		m_source = CaptureSourceOption{};
		m_boundary.reset();
		m_savedConfigurationBoundary.reset();
		m_interactive = false;
	}

	void CaptureService::releaseBackend()
	{
		if (m_backend && m_backend->isSharing())
		{
			m_backend->stop();
		}
		setPreviewHidden(false);
	}

	void CaptureService::setPreviewHidden(bool hidden)
	{
		if (m_previewHidden == hidden)
		{
			return;
		}
		m_previewHidden = hidden;
		if (m_previewWindowHook)
		{
			m_previewWindowHook(hidden);
		}
	}

	bool CaptureService::sameSource(
		const CaptureSourceOption& first, const CaptureSourceOption& second
	) const
	{
		if (first.m_kind != second.m_kind)
		{
			return false;
		}
		if ((first.m_kind == CaptureSourceKind::NativeWindow ||
			 first.m_kind == CaptureSourceKind::NativeDisplay) &&
			first.m_nativeId != 0 && second.m_nativeId != 0)
		{
			return first.m_nativeId == second.m_nativeId;
		}
		return first.m_hint == second.m_hint;
	}

	void CaptureService::startNext()
	{
		if (m_active || m_queue.isEmpty())
		{
			return;
		}
		const QueueEntry entry = m_queue.dequeue();
		m_active = true;
		++m_generation;
		m_waitingForFrame = false;
		m_waitingForSelection = false;
		m_waitingForSource = false;
		m_interactive = false;
		m_boundary.reset();
		m_savedConfigurationBoundary.reset();
		m_source = CaptureSourceOption{};
		if (entry.m_configuration)
		{
			m_configuration = true;
			m_configurationRequest = entry.m_configurationRequest;
			m_current = CaptureRequest{};
			startConfiguration();
			return;
		}
		m_configuration = false;
		m_configurationRequest = CaptureConfigurationRequest{};
		m_current = entry.m_request;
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

	void CaptureService::startConfiguration()
	{
		m_savedConfigurationBoundary.reset();
		if (m_configurationRequest.m_hasBoundary)
		{
			m_savedConfigurationBoundary =
				CaptureBoundary::fromConfig(m_configurationRequest.m_boundary);
		}
		std::optional<CaptureSourceOption> preselected;
		if (m_savedConfigurationBoundary)
		{
			preselected = m_resolver ? m_resolver(m_configurationRequest.m_boundary)
									 : resolveCaptureSource(m_configurationRequest.m_boundary);
		}
		QVector<CaptureSourceOption> options = enumerateCaptureSources();
		if (preselected)
		{
			const bool present = std::any_of(
				options.constBegin(),
				options.constEnd(),
				[this, &preselected](const CaptureSourceOption& option)
				{
					return sameSource(option, *preselected);
				}
			);
			if (!present)
			{
				options.prepend(*preselected);
			}
		}
		if (options.isEmpty())
		{
			finishConfiguration(
				false,
				{},
				QStringLiteral("No qualified capture source is available for this host.")
			);
			return;
		}
		const quint64 generation = m_generation;
		auto done = [this, generation](std::optional<CaptureSourceOption> source)
		{
			if (generation != m_generation || !m_active || !m_configuration ||
				!m_waitingForSource)
			{
				return;
			}
			m_waitingForSource = false;
			if (!source)
			{
				finishConfiguration(false, {}, QString());
				return;
			}
			startWithSource(*source, true, std::nullopt);
		};
		m_waitingForSource = true;
		if (m_configurationChooser)
		{
			m_configurationChooser(options, preselected, done);
		}
		else if (m_chooser)
		{
			m_chooser(options, done);
		}
		else
		{
			m_waitingForSource = false;
			finishConfiguration(
				false, {}, QStringLiteral("No capture source chooser is available.")
			);
		}
	}

	void CaptureService::startWithSource(
		const CaptureSourceOption& source, bool interactive, std::optional<CaptureBoundary> boundary
	)
	{
		m_source = source;
		m_boundary = boundary;
		m_interactive = interactive;
		m_waitingForFrame = true;
		if (m_configuration)
		{
			setPreviewHidden(true);
		}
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
		if (m_configuration)
		{
			if (!m_configurationSelectionProvider && !m_selectionProvider)
			{
				finishConfiguration(
					false, {}, QStringLiteral("No capture selector is available.")
				);
				return;
			}
			const QImage frozen = image;
			const CaptureSourceOption source = m_source;
			const bool allowFullWindow = source.m_kind == CaptureSourceKind::Window ||
				source.m_kind == CaptureSourceKind::NativeWindow;
			QRect initialRect;
			bool initialFullWindow = false;
			if (m_savedConfigurationBoundary)
			{
				const CaptureBoundary& saved = *m_savedConfigurationBoundary;
				const bool same =
					saved.sourceKind() == captureSourceKindName(source.m_kind) &&
					saved.sourceHint() == source.m_hint;
				if (same)
				{
					initialFullWindow = saved.isFullWindow();
					initialRect = initialFullWindow ? frozen.rect() : saved.rectangle();
					if (!initialFullWindow && !frozen.rect().contains(initialRect))
					{
						initialRect = frozen.rect().intersected(initialRect);
					}
				}
			}
			m_waitingForSelection = true;
			auto done = [this, generation, frozen, source](
							bool accepted, QRect pixels, bool fullWindow)
			{
				if (generation != m_generation || !m_active || !m_waitingForSelection)
				{
					return;
				}
				m_waitingForSelection = false;
				if (!accepted)
				{
					finishConfiguration(false, {}, QString());
					return;
				}
				if (frozen.isNull())
				{
					finishConfiguration(
						false, {}, QStringLiteral("Capture source produced no image.")
					);
					return;
				}
				QRect selected = pixels;
				if (fullWindow)
				{
					selected = frozen.rect();
				}
				else if (!frozen.rect().contains(selected) || selected.isEmpty())
				{
					finishConfiguration(
						false, {}, QStringLiteral("Selection is outside the selected source.")
					);
					return;
				}
				const auto boundary =
					CaptureBoundary::fromSource(source, frozen.size(), selected, fullWindow);
				if (!boundary)
				{
					finishConfiguration(
						false, {}, QStringLiteral("Selected capture bounds are invalid.")
					);
					return;
				}
				QString error;
				if (m_boundaryCommitter &&
					!m_boundaryCommitter(
						m_configurationRequest.m_project,
						boundary->toConfig(),
						m_configurationRequest.m_generation,
						true,
						&error
					))
				{
					finishConfiguration(
						false,
						boundary->toConfig(),
						error.isEmpty() ? QStringLiteral("Could not save capture area.") : error
					);
					return;
				}
				finishConfiguration(true, boundary->toConfig(), QString());
			};
			if (m_configurationSelectionProvider)
			{
				m_configurationSelectionProvider(
					frozen, allowFullWindow, initialRect, initialFullWindow, done
				);
			}
			else
			{
				m_selectionProvider(frozen, allowFullWindow, done);
			}
			return;
		}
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
					if (m_boundaryCommitter)
					{
						QString saveError;
						if (!m_boundaryCommitter(
								m_current.m_project,
								boundary->toConfig(),
								m_current.m_boundaryGeneration,
								false,
								&saveError
							))
						{
							emit boundarySaveFailed(
								m_current.m_project,
								boundary->toConfig(),
								m_current.m_boundaryGeneration,
								saveError.isEmpty()
									? QStringLiteral("Could not save capture area.")
									: saveError
							);
						}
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
		if (m_configuration)
		{
			finishConfiguration(false, {}, error);
			return;
		}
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
		if (m_configuration)
		{
			finishConfiguration(false, {}, QString());
			return;
		}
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

	void CaptureService::finishConfiguration(
		bool accepted, const CaptureBoundaryConfig& boundary, const QString& error
	)
	{
		m_timeout.stop();
		const CaptureConfigurationRequest configuration = m_configurationRequest;
		const bool wasActive = m_active && m_configuration;
		m_waitingForFrame = false;
		m_waitingForSelection = false;
		m_waitingForSource = false;
		releaseBackend();
		clearActive();
		if (wasActive)
		{
			emit boundaryConfigurationFinished(
				configuration.m_project,
				configuration.m_configurationId,
				accepted,
				boundary,
				error
			);
		}
		startNext();
	}
} // namespace deck
