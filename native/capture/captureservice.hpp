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
	class CaptureService : public QObject
	{
		Q_OBJECT
	public:
		using SourceChooser = std::function<void(
			const QVector<CaptureSourceOption>& options,
			std::function<void(std::optional<CaptureSourceOption>)> done
		)>;
		using SelectionProvider = std::function<void(
			const QImage& frozenFrame,
			bool allowFullWindow,
			std::function<void(bool accepted, QRect pixels, bool fullWindow)> done
		)>;
		using SourceResolver =
			std::function<std::optional<CaptureSourceOption>(const CaptureBoundaryConfig&)>;

		explicit CaptureService(CaptureBackend* backend, QObject* parent = nullptr);
		~CaptureService() override;

		void setSourceChooser(SourceChooser chooser);
		void setSelectionProvider(SelectionProvider provider);
		void setSourceResolver(SourceResolver resolver);
		void setCaptureTimeoutMs(int milliseconds);
		void handleRequest(const CaptureRequest& request);
		void cancel(const QString& jobId);
		bool isBusy() const;
		QString activeJobId() const;

	signals:
		void captureCompleted(const QString& jobId, const QImage& image, const QString& error);
		void captureCancelled(const QString& jobId);
		void boundarySelected(const QString& project, const deck::CaptureBoundaryConfig& boundary);
		void sharingChanged(bool sharing, const QString& description);

	private:
		void startNext();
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
		void releaseBackend();
		void clearActive();

		CaptureBackend* m_backend;
		QQueue<CaptureRequest> m_queue;
		CaptureRequest m_current;
		CaptureSourceOption m_source;
		std::optional<CaptureBoundary> m_boundary;
		QTimer m_timeout;
		SourceChooser m_chooser;
		SelectionProvider m_selectionProvider;
		SourceResolver m_resolver;
		int m_captureTimeoutMs = 5000;
		quint64 m_generation = 0;
		bool m_active = false;
		bool m_interactive = false;
		bool m_waitingForFrame = false;
		bool m_waitingForSelection = false;
		bool m_waitingForSource = false;
	};
} // namespace deck
