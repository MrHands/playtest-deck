#include <QApplication>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>
#include <cstdio>
#include <optional>

#include "audiorecorder.hpp"
#include "bugdialog.hpp"
#include "captureselector.hpp"
#include "captureservice.hpp"
#include "capturesourcepicker.hpp"
#include "capturestream.hpp"
#include "commandrouter.hpp"
#include "diagnosticsdialog.hpp"
#include "gitmetadataprovider.hpp"
#include "imageeditordialog.hpp"
#include "localcommandclient.hpp"
#include "localcommandserver.hpp"
#include "mainwindow.hpp"
#include "projectstore.hpp"
#include "reportexporter.hpp"
#include "sessioncontroller.hpp"
#include "sessionstore.hpp"
#include "speechruntime.hpp"
#include "speechsetup.hpp"
#include "startupmanager.hpp"
#include "transcriptionqueue.hpp"
#include "traycontroller.hpp"
#include "workeradapter.hpp"

namespace
{
	QString configArgument(const QStringList& arguments)
	{
		for (int index = 1; index < arguments.size(); ++index)
		{
			const QString& argument = arguments.at(index);
			if (argument == QStringLiteral("--config") && index + 1 < arguments.size())
			{
				return arguments.at(index + 1);
			}
			if (argument.startsWith(QStringLiteral("--config=")))
			{
				return argument.mid(QStringLiteral("--config=").size());
			}
		}
		return qEnvironmentVariable("PLAYTEST_CONFIG");
	}

	bool createEmptyConfig(const QString& path, QString* error)
	{
		QDir().mkpath(QFileInfo(path).absolutePath());
		QJsonObject config;
		config.insert(QStringLiteral("outputDir"), QStringLiteral("sessions"));
		config.insert(QStringLiteral("projects"), QJsonObject());
		QJsonObject recording;
		recording.insert(QStringLiteral("maxSeconds"), 600);
		config.insert(QStringLiteral("recording"), recording);
		QSaveFile file(path);
		const QByteArray bytes = QJsonDocument(config).toJson(QJsonDocument::Indented);
		if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
		{
			if (error)
			{
				*error = file.errorString();
			}
			return false;
		}
		return true;
	}
} // namespace

int main(int argc, char** argv)
{
	QApplication app(argc, argv);
	QApplication::setOrganizationName(QStringLiteral("PlaytestDeck"));
	QApplication::setApplicationName(QStringLiteral("PlaytestDeck"));
	QApplication::setApplicationDisplayName(QStringLiteral("Playtest Deck"));
	QApplication::setApplicationVersion(QStringLiteral(DECK_PRODUCT_VERSION));
	QApplication::setQuitOnLastWindowClosed(false);

	const QStringList arguments = app.arguments();
	const bool trayLaunch = arguments.contains(QStringLiteral("--tray"));

	deck::LocalCommandServer commandServer;
	QString error;
	if (!commandServer.listen(&error))
	{
		deck::LocalCommandClient client;
		if (client.activate(1500))
		{
			return 0;
		}
		std::fprintf(stderr, "Playtest Deck: %s\n", qPrintable(error));
		return 1;
	}

	const QString dataDirectory = deck::ProjectStore::defaultDataDirectory();
	QDir().mkpath(dataDirectory);
	QString configPath = configArgument(arguments);
	if (configPath.isEmpty())
	{
		configPath = deck::ProjectStore::defaultConfigPath(dataDirectory);
	}
	deck::ProjectStore projects;
	bool loaded = false;
	if (QFileInfo::exists(configPath))
	{
		loaded = projects.load(configPath, &error);
		while (!loaded)
		{
			QMessageBox box;
			box.setIcon(QMessageBox::Critical);
			box.setWindowTitle(QStringLiteral("Playtest Deck configuration"));
			box.setText(QStringLiteral("Cannot load configuration:\n") + error);
			box.setInformativeText(QStringLiteral(
				"Choose another configuration file or recover by keeping the original as a "
				"backup and creating a new empty configuration."
			));
			auto* chooseButton = box.addButton(
				QStringLiteral("Choose another configuration…"), QMessageBox::AcceptRole
			);
			auto* recoverButton = box.addButton(
				QStringLiteral("Recover as new configuration"), QMessageBox::ActionRole
			);
			box.addButton(QMessageBox::Cancel);
			box.exec();
			if (box.clickedButton() == chooseButton)
			{
				const QString selected = QFileDialog::getOpenFileName(
					nullptr,
					QStringLiteral("Choose Playtest Deck configuration"),
					QFileInfo(configPath).absolutePath(),
					QStringLiteral("Playtest Deck configuration (*.json);;All files (*)")
				);
				if (selected.isEmpty())
				{
					continue;
				}
				configPath = selected;
				error.clear();
				loaded = projects.load(configPath, &error);
				if (!loaded && error.isEmpty())
				{
					error = QStringLiteral("Cannot load selected configuration");
				}
				continue;
			}
			if (box.clickedButton() == recoverButton)
			{
				QString backup = configPath + QStringLiteral(".backup-") +
					QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss"));
				int suffix = 1;
				while (QFileInfo::exists(backup))
				{
					backup = configPath + QStringLiteral(".backup-") +
						QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss")
						) +
						QStringLiteral("-") + QString::number(suffix++);
				}
				if (!QFile::rename(configPath, backup))
				{
					error = QStringLiteral("Cannot preserve the original configuration file");
					continue;
				}
				error.clear();
				loaded = createEmptyConfig(configPath, &error) && projects.load(configPath, &error);
				continue;
			}
			return 1;
		}
	}
	else
	{
		if (!createEmptyConfig(configPath, &error) || !projects.load(configPath, &error))
		{
			QMessageBox::critical(
				nullptr,
				QStringLiteral("Playtest Deck configuration"),
				QStringLiteral("Cannot create configuration:\n") + error
			);
			return 1;
		}
	}

	deck::SessionStore store;
	if (!store.setOutputDirectory(projects.outputDirectory(), &error))
	{
		QMessageBox::critical(
			nullptr,
			QStringLiteral("Playtest Deck"),
			QStringLiteral("Cannot prepare native data directory:\n") + error
		);
		return 1;
	}
	if (!store.acquireWriterLock(&error))
	{
		QMessageBox::critical(
			nullptr,
			QStringLiteral("Playtest Deck"),
			QStringLiteral("Another writer owns the native data directory:\n") + error
		);
		return 1;
	}
	const QString nowIso = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
	if (!store.recover(nowIso, &error))
	{
		QMessageBox::critical(
			nullptr,
			QStringLiteral("Playtest Deck"),
			QStringLiteral("Cannot recover native sessions:\n") + error
		);
		return 1;
	}

	deck::GitMetadataProvider gitProvider;
	deck::SessionController controller(&projects, &store);
	QPointer<deck::SessionController> controllerGuard(&controller);
	QObject::connect(
		&controller,
		&deck::SessionController::gitSnapshotRequested,
		&gitProvider,
		[controllerGuard, &gitProvider](const QString& jobId, const QString& repo)
		{
			gitProvider.snapshot(
				repo,
				[controllerGuard, jobId](const deck::GitSnapshotResult& result)
				{
					if (controllerGuard)
					{
						controllerGuard->completeGit(jobId, result);
					}
				}
			);
		}
	);

	deck::SpeechModelManager speechModels(
		deck::SpeechModelManager::defaultCacheRoot(),
		deck::SpeechModelManager::defaultManifestPath(QCoreApplication::applicationDirPath())
	);
	deck::SpeechSetupController speechSetup(&projects, &speechModels);
	MainWindow window(&projects, &controller);
	window.setSpeechSetup(&speechSetup);
	TrayController tray;
	window.setCapabilities(true, true, true, true);
	QHash<QString, QPointer<BugDialog>> bugDialogs;
	deck::StartupManager startupManager;
	QObject::connect(
		&window,
		&MainWindow::diagnosticsRequested,
		&controller,
		[&projects, &speechSetup, &window, &startupManager, &controller]()
		{
			auto* dialog = new DiagnosticsDialog(
				&projects,
				&speechSetup,
				[&startupManager]()
				{
					const auto status =
						startupManager.status(QCoreApplication::applicationFilePath());
					if (!status.m_error.isEmpty())
					{
						return QStringLiteral("Enabled: %1 · %2\n%3\n%4")
							.arg(status.m_enabled ? QStringLiteral("yes") : QStringLiteral("no"))
							.arg(status.m_mechanism)
							.arg(status.m_location)
							.arg(status.m_error);
					}
					return QStringLiteral("Enabled: %1 · %2\n%3")
						.arg(status.m_enabled ? QStringLiteral("yes") : QStringLiteral("no"))
						.arg(status.m_mechanism)
						.arg(status.m_location);
				},
				[&startupManager](bool enabled, QString* error)
				{
					return startupManager.setEnabled(
						enabled, QCoreApplication::applicationFilePath(), error
					);
				},
				&window,
				[&controller]()
				{
					return controller.projectActivity();
				}
			);
			dialog->setAttribute(Qt::WA_DeleteOnClose);
			dialog->show();
			dialog->raise();
		}
	);
	QObject::connect(
		&controller,
		&deck::SessionController::draftDialogRequested,
		&controller,
		[&controller, &bugDialogs](const QString& sessionKey, const QString& draftId)
		{
			QPointer<BugDialog>& dialog = bugDialogs[draftId];
			if (!dialog)
			{
				dialog = new BugDialog(&controller, sessionKey, draftId, nullptr);
				QObject::connect(
					dialog,
					&QObject::destroyed,
					&controller,
					[&bugDialogs, draftId]()
					{
						bugDialogs.remove(draftId);
					}
				);
			}
			dialog->refreshFromState();
			dialog->show();
			dialog->raise();
			dialog->activateWindow();
		}
	);
	QObject::connect(
		&controller,
		&deck::SessionController::draftClosed,
		&controller,
		[&bugDialogs](const QString&, const QString& draftId)
		{
			if (QPointer<BugDialog> dialog = bugDialogs.value(draftId))
			{
				dialog->close();
			}
		}
	);
	deck::CaptureStream captureStream;
	deck::CaptureService captureService(&captureStream);
	QPointer<QDialog> captureAreaDialog;
	QObject::connect(
		&controller,
		&deck::SessionController::captureRequested,
		&captureService,
		&deck::CaptureService::handleRequest
	);
	QObject::connect(
		&captureService,
		&deck::CaptureService::captureCompleted,
		&controller,
		&deck::SessionController::completeCapture
	);
	QObject::connect(
		&captureService,
		&deck::CaptureService::captureCancelled,
		&controller,
		&deck::SessionController::cancelCapture
	);
	captureService.setBoundaryCommitter(
		[&controller](
			const QString& projectId,
			const deck::CaptureBoundaryConfig& boundary,
			quint64 generation,
			bool,
			QString* error
		)
		{
			return controller.setProjectBoundary(projectId, boundary, generation, error);
		}
	);
	QObject::connect(
		&captureService,
		&deck::CaptureService::boundarySaveFailed,
		&window,
		[&window](
			const QString& projectId,
			const deck::CaptureBoundaryConfig& boundary,
			quint64 generation,
			const QString& error
		)
		{
			window.showCaptureAreaRetry(projectId, boundary, false, generation, error);
		}
	);
	QObject::connect(
		&window,
		&MainWindow::captureAreaRequested,
		&captureService,
		[&projects, &controller, &captureService](const QString& projectId)
		{
			deck::CaptureConfigurationRequest request;
			request.m_project = projectId;
			request.m_generation = controller.projectBoundaryGeneration(projectId);
			if (const auto boundary = projects.boundary(projectId);
				boundary && boundary->isValid())
			{
				request.m_boundary = *boundary;
				request.m_hasBoundary = true;
			}
			captureService.configureBoundary(request);
		}
	);
	QObject::connect(
		&window,
		&MainWindow::captureAreaCancelRequested,
		&captureService,
		&deck::CaptureService::cancelConfiguration
	);
	QObject::connect(
		&captureService,
		&deck::CaptureService::boundaryConfigurationStarted,
		&window,
		[&controller, &window](const QString& projectId, const QString&)
		{
			controller.setCaptureAreaSelectionActive(true, projectId);
			window.setCaptureAreaConfigurationActive(true, projectId);
		}
	);
	QObject::connect(
		&captureService,
		&deck::CaptureService::boundaryConfigurationFinished,
		&window,
		[&controller, &window](
			const QString& projectId,
			const QString&,
			bool accepted,
			const deck::CaptureBoundaryConfig& boundary,
			const QString& error
		)
		{
			controller.setCaptureAreaSelectionActive(false, projectId);
			window.captureAreaConfigurationFinished(projectId, accepted, boundary, error);
		}
	);
	QObject::connect(
		&controller,
		&deck::SessionController::activeSessionChanged,
		&captureService,
		&deck::CaptureService::cancelConfiguration
	);
	captureService.setSourceChooser(
		[&window, &controller](
			const QVector<deck::CaptureSourceOption>& options,
			std::function<void(std::optional<deck::CaptureSourceOption>)> done
		)
		{
			if (!controller.activeSession())
			{
				done(std::nullopt);
				return;
			}
			CaptureSourcePicker picker(options, &window);
			if (picker.exec() == QDialog::Accepted)
			{
				done(picker.selectedSource());
			}
			else
			{
				done(std::nullopt);
			}
		}
	);
	captureService.setSelectionProvider(
		[&window](
			const QImage& frozenFrame,
			bool allowFullWindow,
			std::function<void(bool, QRect, bool)> done
		)
		{
			CaptureSelector selector(frozenFrame, allowFullWindow, &window);
			if (selector.exec() == QDialog::Accepted)
			{
				done(true, selector.selectedPixels(), selector.fullWindowSelected());
			}
			else
			{
				done(false, QRect(), false);
			}
		}
	);
	captureService.setConfigurationSourceChooser(
		[&window, &captureAreaDialog](
			const QVector<deck::CaptureSourceOption>& options,
			const std::optional<deck::CaptureSourceOption>& preselected,
			std::function<void(std::optional<deck::CaptureSourceOption>)> done
		)
		{
			CaptureSourcePicker picker(options, preselected, &window);
			captureAreaDialog = &picker;
			const int result = picker.exec();
			captureAreaDialog = nullptr;
			if (result == QDialog::Accepted)
			{
				done(picker.selectedSource());
			}
			else
			{
				done(std::nullopt);
			}
		}
	);
	captureService.setConfigurationSelectionProvider(
		[&window, &captureAreaDialog](
			const QImage& frozenFrame,
			bool allowFullWindow,
			const QRect& initialRect,
			bool initialFullWindow,
			std::function<void(bool, QRect, bool)> done
		)
		{
			CaptureSelector selector(frozenFrame, allowFullWindow, &window);
			selector.setInitialSelection(initialRect, initialFullWindow);
			captureAreaDialog = &selector;
			const int result = selector.exec();
			captureAreaDialog = nullptr;
			if (result == QDialog::Accepted)
			{
				done(true, selector.selectedPixels(), selector.fullWindowSelected());
			}
			else
			{
				done(false, QRect(), false);
			}
		}
	);
	QObject::connect(
		&captureService,
		&deck::CaptureService::boundaryConfigurationFinished,
		&window,
		[&captureAreaDialog](
			const QString&,
			const QString&,
			bool,
			const deck::CaptureBoundaryConfig&,
			const QString&
		)
		{
			if (captureAreaDialog)
			{
				captureAreaDialog->reject();
			}
		}
	);
	bool hiddenForPreview = false;
	captureService.setPreviewWindowHook(
		[&window, &hiddenForPreview](bool hidden)
		{
			if (hidden)
			{
				if (window.isVisible())
				{
					hiddenForPreview = true;
					window.hide();
				}
			}
			else if (hiddenForPreview)
			{
				hiddenForPreview = false;
				window.show();
			}
		}
	);

	deck::AudioRecorder audioRecorder;
	deck::WorkerAdapter workerAdapter;
	deck::TranscriptionQueue transcriptionQueue;
	QString recordingJobId;
	QObject::connect(
		&controller,
		&deck::SessionController::imageEditRequested,
		&window,
		[&controller, &window](const QString& jobId, const QImage& originalImage)
		{
			ImageEditorDialog dialog(originalImage, {}, &window);
			if (dialog.exec() == QDialog::Accepted)
			{
				controller.completeEditedCapture(jobId, dialog.strokes(), dialog.renderedImage());
			}
			else
			{
				controller.cancelCapture(jobId);
			}
		}
	);
	QObject::connect(
		&controller,
		&deck::SessionController::recordingStartRequested,
		&audioRecorder,
		[&audioRecorder, &controller, &projects, &recordingJobId](
			const deck::RecordingStartRequest& request
		)
		{
			recordingJobId = request.m_jobId;
			QString error;
			if (!audioRecorder.start(
					request.m_destination,
					projects.recording().m_audioDeviceId,
					request.m_maxSeconds,
					&error
				))
			{
				if (recordingJobId == request.m_jobId)
				{
					recordingJobId.clear();
					controller.completeRecording(
						request.m_jobId,
						false,
						error.isEmpty() ? QStringLiteral("Microphone could not be started") : error
					);
				}
			}
		}
	);
	QObject::connect(
		&controller,
		&deck::SessionController::recordingStopRequested,
		&audioRecorder,
		[&audioRecorder, &controller, &recordingJobId](const deck::RecordingStopRequest& request)
		{
			if (audioRecorder.isRecording())
			{
				audioRecorder.stop();
				return;
			}
			if (recordingJobId == request.m_jobId)
			{
				recordingJobId.clear();
				controller.completeRecording(
					request.m_jobId,
					false,
					QStringLiteral("Microphone is not recording; recording was not completed")
				);
			}
		}
	);
	QObject::connect(
		&audioRecorder,
		&deck::AudioRecorder::recordingFinished,
		&controller,
		[&controller, &recordingJobId](bool audioAvailable, const QString&, const QString& error)
		{
			if (!recordingJobId.isEmpty())
			{
				const QString jobId = recordingJobId;
				recordingJobId.clear();
				controller.completeRecording(jobId, audioAvailable, error);
			}
		}
	);
	bool workerConfigurationPending = false;
	const auto applyWorkerOptions =
		[&projects, &speechSetup, &workerAdapter, &transcriptionQueue, &workerConfigurationPending](
		)
	{
		if (transcriptionQueue.isBusy())
		{
			workerConfigurationPending = true;
			return;
		}
		deck::SpeechRuntimeOptions runtimeOptions;
		runtimeOptions.m_applicationDirectory = QCoreApplication::applicationDirPath();
		runtimeOptions.m_workingDirectory = QDir::currentPath();
		runtimeOptions.m_configuredPython = projects.whisper().m_python;
		const deck::SpeechRuntime runtime = deck::SpeechRuntimeResolver::resolve(runtimeOptions);
		deck::WorkerOptions workerOptions;
		workerOptions.m_python = runtime.isValid() ? runtime.m_python : QString();
		workerOptions.m_scriptPath = runtime.isValid() ? runtime.m_script : QString();
		workerOptions.m_model = speechSetup.resolvedModelPath();
		workerOptions.m_device = projects.whisper().m_device;
		workerOptions.m_computeType = projects.whisper().m_computeType;
		workerOptions.m_cpuThreads = projects.whisper().m_cpuThreads;
		workerOptions.m_language = projects.whisper().m_language;
		workerAdapter.close();
		workerAdapter.setOptions(workerOptions);
		workerConfigurationPending = false;
	};
	applyWorkerOptions();
	transcriptionQueue.setTranscriber(
		[&workerAdapter](
			const QString& jobId,
			const QString& audioPath,
			const QString& prompt,
			std::function<void(const deck::TranscriptResult&, const QString&)> done
		)
		{
			workerAdapter.transcribe(jobId, audioPath, prompt, std::move(done));
		}
	);
	transcriptionQueue.setCanceller(
		[&workerAdapter]()
		{
			workerAdapter.cancel();
		}
	);
	QObject::connect(
		&speechSetup,
		&deck::SpeechSetupController::workerConfigurationChanged,
		&workerAdapter,
		[&applyWorkerOptions]()
		{
			applyWorkerOptions();
		}
	);
	QObject::connect(
		&controller,
		&deck::SessionController::transcriptionRequested,
		&transcriptionQueue,
		[&transcriptionQueue, &speechSetup, &controller](const deck::TranscriptionRequest& request)
		{
			if (!speechSetup.canTranscribe())
			{
				const QString message = speechSetup.runtime().isValid()
					? QStringLiteral(
						  "Local transcription model is not installed; audio was kept for later "
						  "transcription"
					  )
					: QStringLiteral(
						  "Local transcription runtime is not installed; audio was kept for later "
						  "transcription"
					  );
				QPointer<deck::SessionController> guard(&controller);
				QTimer::singleShot(
					0,
					&controller,
					[guard, jobId = request.m_jobId, message]()
					{
						if (guard)
						{
							guard->completeTranscription(jobId, deck::TranscriptResult{}, message);
						}
					}
				);
				return;
			}
			deck::TranscriptionQueueJob job;
			job.m_jobId = request.m_jobId;
			job.m_sessionKey = request.m_sessionKey;
			job.m_observationId = request.m_observationId;
			job.m_draftId = request.m_draftId;
			job.m_takeId = request.m_takeId;
			job.m_audioPath = request.m_audioPath;
			job.m_prompt = request.m_prompt;
			transcriptionQueue.submit(job);
		}
	);
	QObject::connect(
		&transcriptionQueue,
		&deck::TranscriptionQueue::jobFinished,
		&controller,
		[&controller, &transcriptionQueue, &workerConfigurationPending, &applyWorkerOptions](
			const QString& jobId, const deck::TranscriptResult& result, const QString& error
		)
		{
			controller.completeTranscription(jobId, result, error);
			if (workerConfigurationPending && !transcriptionQueue.isBusy())
			{
				applyWorkerOptions();
			}
		}
	);

	QObject::connect(
		&captureService,
		&deck::CaptureService::sharingChanged,
		&window,
		&MainWindow::setSharingState
	);
	tray.setController(&controller);
	window.setTrayAvailable(tray.isAvailable());
	QObject::connect(&tray, &TrayController::showRequested, &window, &MainWindow::showAndRaise);
	QObject::connect(&tray, &TrayController::hideRequested, &window, &QWidget::hide);
	QObject::connect(
		&tray, &TrayController::startRequested, &window, &MainWindow::startCurrentSession
	);
	QObject::connect(&tray, &TrayController::endRequested, &window, &MainWindow::endCurrentSession);
	QObject::connect(
		&tray, &TrayController::settingsRequested, &window, &MainWindow::openSettingsDialog
	);
	QObject::connect(
		&controller,
		&deck::SessionController::visibilityRequested,
		&window,
		[&window](bool show)
		{
			if (show)
			{
				window.showAndRaise();
			}
			else
			{
				window.hide();
			}
		}
	);
	QObject::connect(
		&controller,
		&deck::SessionController::notification,
		&tray,
		[&tray](const QString& text, const QString& kind)
		{
			tray.showMessage(QStringLiteral("Playtest Deck"), text, kind);
		}
	);
	QObject::connect(
		&commandServer, &deck::LocalCommandServer::activated, &window, &MainWindow::showAndRaise
	);
	deck::CommandRouter router(&controller);
	deck::ReportExporter reportExporter;
	router.setReportHandler(
		[&controller, &reportExporter]() -> QJsonObject
		{
			const deck::SessionState* latest = controller.latestSession();
			if (!latest)
			{
				QJsonObject error;
				error.insert(
					QStringLiteral("_error"),
					QStringLiteral("No completed or active session to export")
				);
				return error;
			}
			const QString directory = controller.store()->directoryFor(*latest);
			QString error;
			if (!reportExporter.exportSession(*latest, directory, {}, &error))
			{
				QJsonObject result;
				result.insert(QStringLiteral("_error"), error);
				return result;
			}
			QJsonObject payload;
			payload.insert(
				QStringLiteral("report"), QDir(directory).filePath(QStringLiteral("REPORT.md"))
			);
			payload.insert(
				QStringLiteral("observations"),
				QDir(directory).filePath(QStringLiteral("observations.jsonl"))
			);
			payload.insert(QStringLiteral("session"), latest->m_id);
			return payload;
		}
	);
	commandServer.setHandler(
		[&router](const QJsonObject& request)
		{
			return router.handle(request);
		}
	);
	bool cleanedUp = false;
	const auto performCleanup = [&cleanedUp,
								 &controller,
								 &captureService,
								 &captureStream,
								 &audioRecorder,
								 &transcriptionQueue,
								 &workerAdapter]() -> bool
	{
		if (cleanedUp)
		{
			return true;
		}
		controller.beginShutdown();
		captureService.cancelConfiguration();
		if (!captureService.activeJobId().isEmpty())
		{
			captureService.cancel(captureService.activeJobId());
		}
		captureStream.stop();
		audioRecorder.stop();
		transcriptionQueue.cancelAll();
		workerAdapter.close();
		if (!controller.shutdown(15000))
		{
			return false;
		}
		cleanedUp = true;
		return true;
	};
	const auto quitWithDrain = [&window, &controller, &app, &performCleanup]()
	{
		if (!performCleanup())
		{
			controller.cancelShutdown();
			QMessageBox::warning(
				&window,
				QStringLiteral("Playtest Deck"),
				QStringLiteral(
					"Pending writes did not finish. Keep the app open and try quitting again."
				)
			);
			return;
		}
		window.prepareQuit();
		app.quit();
	};
	QObject::connect(&window, &MainWindow::quitRequested, &app, quitWithDrain);
	QObject::connect(&tray, &TrayController::quitRequested, &app, quitWithDrain);
	QObject::connect(
		&app,
		&QCoreApplication::aboutToQuit,
		&window,
		[&window, &store, &performCleanup]()
		{
			window.prepareQuit();
			if (!performCleanup() || !store.waitForWrites(15000))
			{
				std::fprintf(
					stderr, "Playtest Deck: pending writes did not finish during shutdown\n"
				);
			}
		}
	);

	controller.resumePendingWork();
	tray.show();
	if (!trayLaunch || !tray.isAvailable())
	{
		window.showAndRaise();
	}
	return app.exec();
}
