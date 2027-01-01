#pragma once

#include <QImage>
#include <QObject>
#include <QQueue>
#include <QString>
#include <QTimer>
#include <functional>
#include <optional>

#include "../core/sessioncontroller.hpp"
#include "capturebackend.hpp"
#include "captureboundary.hpp"

namespace deck
{
	struct CaptureConfigurationRequest
	{
		QString m_configurationId;
		QString m_project;
		CaptureBoundaryConfig m_boundary;
		bool m_hasBoundary = false;
		quint64 m_generation = 0;
	};

	class CaptureService : public QObject
	{
		Q_OBJECT
	public:
		using SourceChooser = std::function<void(
			const QVector<CaptureSourceOption>& options,
			std::function<void(std::optional<CaptureSourceOption>)> done
		)>;
		using ConfigurationSourceChooser = std::function<void(
			const QVector<CaptureSourceOption>& options,
			const std::optional<CaptureSourceOption>& preselected,
			std::function<void(std::optional<CaptureSourceOption>)> done
		)>;
		using SelectionProvider = std::function<void(
			const QImage& frozenFrame,
			bool allowFullWindow,
			std::function<void(bool accepted, QRect pixels, bool fullWindow)> done
		)>;
		using ConfigurationSelectionProvider = std::function<void(
			const QImage& frozenFrame,
			bool allowFullWindow,
			const QRect& initialRect,
			bool initialFullWindow,
			std::function<void(bool accepted, QRect pixels, bool fullWindow)> done
		)>;
		using SourceResolver =
			std::function<std::optional<CaptureSourceOption>(const CaptureBoundaryConfig&)>;
		using BoundaryCommitter = std::function<bool(
			const QString& projectId,
			const CaptureBoundaryConfig& boundary,
			quint64 generation,
			bool configuration,
			QString* error
		)>;
		using PreviewWindowHook = std::function<void(bool hidden)>;

		explicit CaptureService(CaptureBackend* backend, QObject* parent = nullptr);
		~CaptureService() override;

		void setSourceChooser(SourceChooser chooser);
		void setConfigurationSourceChooser(ConfigurationSourceChooser chooser);
		void setSelectionProvider(SelectionProvider provider);
		void setConfigurationSelectionProvider(ConfigurationSelectionProvider provider);
		void setSourceResolver(SourceResolver resolver);
		void setBoundaryCommitter(BoundaryCommitter committer);
		void setPreviewWindowHook(PreviewWindowHook hook);
		void setCaptureTimeoutMs(int milliseconds);
		void handleRequest(const CaptureRequest& request);
		void configureBoundary(const CaptureConfigurationRequest& request);
		void cancel(const QString& jobId);
		void cancelConfiguration();
		bool isBusy() const;
		bool isConfigurationActive() const;
		QString activeJobId() const;
		QString activeConfigurationId() const;

	signals:
		void captureCompleted(const QString& jobId, const QImage& image, const QString& error);
		void captureCancelled(const QString& jobId);
		void boundarySelected(const QString& project, const deck::CaptureBoundaryConfig& boundary);
		void boundarySaveFailed(
			const QString& project,
			const deck::CaptureBoundaryConfig& boundary,
			quint64 generation,
			const QString& error
		);
		void boundaryConfigurationStarted(
			const QString& project, const QString& configurationId
		);
		void boundaryConfigurationFinished(
			const QString& project,
			const QString& configurationId,
			bool accepted,
			const deck::CaptureBoundaryConfig& boundary,
			const QString& error
		);
		void sharingChanged(bool sharing, const QString& description);

	private:
		struct QueueEntry
		{
			bool m_configuration = false;
			CaptureRequest m_request;
			CaptureConfigurationRequest m_configurationRequest;
		};

		void startNext();
		void startConfiguration();
		void startWithSource(
			const CaptureSourceOption& source,
			bool interactive,
			std::optional<CaptureBoundary> boundary
		);
		void invokeBackend(const CaptureSourceOption& source);
		void onFrame(const QImage& image, qint64 sourceTimeUs);
		void onFailed(const QString& message);
		void onTimeout();
		void finishWithImage(const QImage& cropped);
		void finishWithError(const QString& error);
		void finishCancelled();
		void finishConfiguration(
			bool accepted, const CaptureBoundaryConfig& boundary, const QString& error
		);
		void releaseBackend();
		void clearActive();
		void setPreviewHidden(bool hidden);
		bool sameSource(const CaptureSourceOption& first, const CaptureSourceOption& second) const;

		CaptureBackend* m_backend;
		QQueue<QueueEntry> m_queue;
		CaptureRequest m_current;
		CaptureConfigurationRequest m_configurationRequest;
		CaptureSourceOption m_source;
		std::optional<CaptureBoundary> m_boundary;
		std::optional<CaptureBoundary> m_savedConfigurationBoundary;
		QTimer m_timeout;
		SourceChooser m_chooser;
		ConfigurationSourceChooser m_configurationChooser;
		SelectionProvider m_selectionProvider;
		ConfigurationSelectionProvider m_configurationSelectionProvider;
		SourceResolver m_resolver;
		BoundaryCommitter m_boundaryCommitter;
		PreviewWindowHook m_previewWindowHook;
		int m_captureTimeoutMs = 5000;
		quint64 m_generation = 0;
		quint64 m_configurationCounter = 0;
		bool m_active = false;
		bool m_configuration = false;
		bool m_interactive = false;
		bool m_waitingForFrame = false;
		bool m_waitingForSelection = false;
		bool m_waitingForSource = false;
		bool m_previewHidden = false;
	};
} // namespace deck
