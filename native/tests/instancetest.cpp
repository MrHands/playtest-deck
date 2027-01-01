#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>
#include <QUuid>

#include "diagnosticsdialog.hpp"
#include "instancetest.hpp"
#include "localcommandclient.hpp"
#include "localcommandserver.hpp"
#include "mainwindow.hpp"
#include "projectstore.hpp"
#include "sessioncontroller.hpp"
#include "sessionstore.hpp"
#include "speechruntime.hpp"
#include "traycontroller.hpp"

namespace
{
	QString uniqueEndpoint()
	{
		return QStringLiteral("playtest-deck-test-") +
			QUuid::createUuid().toString(QUuid::WithoutBraces);
	}

	QString createTestConfig(const QString& directory)
	{
		QJsonObject project;
		project.insert(QStringLiteral("label"), QStringLiteral("Demo"));
		QJsonObject projects;
		projects.insert(QStringLiteral("demo"), project);
		QJsonObject recording;
		recording.insert(QStringLiteral("maxSeconds"), 30);
		QJsonObject config;
		config.insert(QStringLiteral("outputDir"), QStringLiteral("sessions"));
		config.insert(QStringLiteral("projects"), projects);
		config.insert(QStringLiteral("recording"), recording);
		const QString path = QDir(directory).filePath(QStringLiteral("config.json"));
		QFile file(path);
		file.open(QIODevice::WriteOnly);
		file.write(QJsonDocument(config).toJson());
		file.close();
		return path;
	}
} // namespace

void InstanceTest::secondLaunchActivatesOwnerWithoutReplacingIt()
{
	deck::LocalCommandServer owner;
	const QString endpoint = uniqueEndpoint();
	owner.setEndpointName(endpoint);
	QString error;
	QVERIFY2(owner.listen(&error), qPrintable(error));
	QVERIFY(owner.isListening());
	QSignalSpy activated(&owner, &deck::LocalCommandServer::activated);

	deck::LocalCommandClient secondLaunch;
	secondLaunch.setEndpointName(endpoint);
	QVERIFY(secondLaunch.activate(2000));
	QTRY_COMPARE(activated.count(), 1);

	deck::LocalCommandServer duplicate;
	duplicate.setEndpointName(endpoint);
	QVERIFY(!duplicate.listen(&error));
	QVERIFY(error.contains(QStringLiteral("live")));
	QVERIFY(owner.isListening());
	QVERIFY(!duplicate.isListening());

	deck::LocalCommandClient thirdLaunch;
	thirdLaunch.setEndpointName(endpoint);
	QVERIFY(thirdLaunch.activate(2000));
	QTRY_COMPARE(activated.count(), 2);
	owner.close();
	QVERIFY(!owner.isListening());
}

void InstanceTest::requestsAreBoundedValidatedAndIdempotent()
{
	deck::LocalCommandServer server;
	server.setEndpointName(uniqueEndpoint());
	QString error;
	QVERIFY2(server.listen(&error), qPrintable(error));
	server.setMaxLineBytes(1024);
	server.setMaxQueuedRequests(4);
	int handlerCalls = 0;
	server.setHandler(
		[&handlerCalls](const QJsonObject& request)
		{
			++handlerCalls;
			QJsonObject response;
			response.insert(QStringLiteral("accepted"), true);
			response.insert(QStringLiteral("command"), request.value(QStringLiteral("command")));
			return response;
		}
	);

	deck::LocalCommandClient client;
	client.setEndpointName(server.endpointName());

	QJsonObject request;
	request.insert(QStringLiteral("command"), QStringLiteral("status"));
	request.insert(QStringLiteral("id"), QStringLiteral("fixed-request-id"));
	const QJsonObject first = client.sendRequest(request, 2000);
	QVERIFY(first.value(QStringLiteral("accepted")).toBool());
	QCOMPARE(first.value(QStringLiteral("id")).toString(), QStringLiteral("fixed-request-id"));
	QCOMPARE(handlerCalls, 1);

	const QJsonObject retried = client.sendRequest(request, 2000);
	QVERIFY(retried.value(QStringLiteral("accepted")).toBool());
	QVERIFY(retried.value(QStringLiteral("stale")).toBool());
	QCOMPARE(handlerCalls, 1);
	QVERIFY(server.responseCacheSize() >= 1);

	QJsonObject distinct = request;
	distinct.insert(QStringLiteral("id"), QStringLiteral("second-request-id"));
	QVERIFY(client.sendRequest(distinct, 2000).value(QStringLiteral("accepted")).toBool());
	QCOMPARE(handlerCalls, 2);

	QJsonObject badField;
	badField.insert(QStringLiteral("id"), QStringLiteral("bad-field"));
	badField.insert(QStringLiteral("command"), QStringLiteral("status"));
	badField.insert(QStringLiteral("executable"), QStringLiteral("calc.exe"));
	const QJsonObject badFieldResponse = client.sendRequest(badField, 2000);
	QVERIFY(!badFieldResponse.value(QStringLiteral("accepted")).toBool());
	QVERIFY(
		badFieldResponse.value(QStringLiteral("error")).toString().contains(QStringLiteral("field"))
	);
	QCOMPARE(handlerCalls, 2);

	QJsonObject badVersion;
	badVersion.insert(QStringLiteral("v"), 99);
	badVersion.insert(QStringLiteral("id"), QStringLiteral("bad-version"));
	badVersion.insert(QStringLiteral("command"), QStringLiteral("status"));
	const QJsonObject badVersionResponse = client.sendRequest(badVersion, 2000);
	QVERIFY(!badVersionResponse.value(QStringLiteral("accepted")).toBool());
	QVERIFY(badVersionResponse.value(QStringLiteral("error"))
				.toString()
				.contains(QStringLiteral("version")));

	QJsonObject oversize;
	oversize.insert(QStringLiteral("id"), QStringLiteral("oversize"));
	oversize.insert(QStringLiteral("command"), QStringLiteral("status"));
	oversize.insert(QStringLiteral("text"), QString(1500, QLatin1Char('x')));
	const QJsonObject oversizeResponse = client.sendRequest(oversize, 2000);
	QVERIFY(!oversizeResponse.value(QStringLiteral("accepted")).toBool());
	QCOMPARE(handlerCalls, 2);
	server.close();
}

void InstanceTest::diagnosticsDialogGeneratesLaunchersForAllProjects()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	QJsonObject firstProject;
	firstProject.insert(QStringLiteral("label"), QStringLiteral("Demo"));
	QJsonObject secondProject;
	secondProject.insert(QStringLiteral("label"), QStringLiteral("Second"));
	QJsonObject projectsObject;
	projectsObject.insert(QStringLiteral("demo"), firstProject);
	projectsObject.insert(QStringLiteral("second"), secondProject);
	QJsonObject recording;
	recording.insert(QStringLiteral("maxSeconds"), 30);
	QJsonObject config;
	config.insert(QStringLiteral("outputDir"), QStringLiteral("sessions"));
	config.insert(QStringLiteral("projects"), projectsObject);
	config.insert(QStringLiteral("recording"), recording);
	const QString configPath = QDir(temporary.path()).filePath(QStringLiteral("config.json"));
	QFile file(configPath);
	QVERIFY(file.open(QIODevice::WriteOnly));
	file.write(QJsonDocument(config).toJson());
	file.close();
	deck::ProjectStore projects;
	QString error;
	QVERIFY2(projects.load(configPath, &error), qPrintable(error));

	DiagnosticsDialog dialog(&projects, nullptr, {}, {}, nullptr);
	dialog.generateLaunchers();
	const QDir output(QDir(projects.dataDirectory()).filePath(QStringLiteral("mirabox")));
	QVERIFY(QFileInfo::exists(output.filePath(QStringLiteral("start-demo.sh"))));
	QVERIFY(QFileInfo::exists(output.filePath(QStringLiteral("start-second.sh"))));
	QFile tsv(output.filePath(QStringLiteral("buttons.tsv")));
	QVERIFY(tsv.open(QIODevice::ReadOnly));
	const QString tsvContent = QString::fromUtf8(tsv.readAll());
	QVERIFY(tsvContent.contains(QStringLiteral("start-demo\t")));
	QVERIFY(tsvContent.contains(QStringLiteral("start-second\t")));
	QString launcherStatus;
	for (QLabel* label : dialog.findChildren<QLabel*>())
	{
		if (label->text().contains(QStringLiteral("Generated")))
		{
			launcherStatus = label->text();
		}
	}
	QVERIFY2(launcherStatus.contains(output.path()), qPrintable(launcherStatus));
}

void InstanceTest::trayFallbackKeepsWindowUsable()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QString configPath = createTestConfig(temporary.path());
	deck::ProjectStore projects;
	QString error;
	QVERIFY2(projects.load(configPath, &error), qPrintable(error));
	deck::SessionStore store;
	QVERIFY2(store.setOutputDirectory(projects.outputDirectory(), &error), qPrintable(error));
	QVERIFY2(store.acquireWriterLock(&error), qPrintable(error));
	QVERIFY2(store.recover(QStringLiteral("2026-12-28T00:00:00.000Z"), &error), qPrintable(error));
	deck::SessionController controller(&projects, &store);

	TrayController tray;
	if (!tray.isAvailable())
	{
		tray.showMessage(
			QStringLiteral("Playtest Deck"), QStringLiteral("No tray"), QStringLiteral("info")
		);
		QVERIFY(tray.tooltip().isEmpty());
	}
	tray.setController(&controller);
	MainWindow window(&projects, &controller);
	window.setTrayAvailable(tray.isAvailable());
	QSignalSpy quitRequested(&window, &MainWindow::quitRequested);
	window.show();
	QVERIFY(window.isVisible());
	if (!tray.isAvailable())
	{
		window.close();
		QTRY_COMPARE(quitRequested.count(), 1);
	}
	window.prepareQuit();
}

void InstanceTest::diagnosticsSetupUsesInstalledWorkerLayout()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QDir root(temporary.path());
	QJsonObject project;
	project.insert(QStringLiteral("label"), QStringLiteral("Demo"));
	QJsonObject projects;
	projects.insert(QStringLiteral("demo"), project);
	QJsonObject recording;
	recording.insert(QStringLiteral("maxSeconds"), 30);
	QJsonObject whisper;
	whisper.insert(QStringLiteral("model"), QStringLiteral("small"));
	whisper.insert(QStringLiteral("device"), QStringLiteral("cpu"));
	whisper.insert(QStringLiteral("computeType"), QStringLiteral("int8"));
	QJsonObject config;
	config.insert(QStringLiteral("outputDir"), QStringLiteral("sessions"));
	config.insert(QStringLiteral("projects"), projects);
	config.insert(QStringLiteral("recording"), recording);
	config.insert(QStringLiteral("whisper"), whisper);
	const QString configPath = root.filePath(QStringLiteral("config.json"));
	QFile file(configPath);
	QVERIFY(file.open(QIODevice::WriteOnly));
	file.write(QJsonDocument(config).toJson());
	file.close();
	deck::ProjectStore store;
	QString error;
	QVERIFY2(store.load(configPath, &error), qPrintable(error));

	const QString appDir = root.filePath(QStringLiteral("app/bin"));
	const QString runtimeRoot =
		root.filePath(QStringLiteral("app/share/playtest-deck/worker-runtime"));
	QDir().mkpath(runtimeRoot);
	const auto writeFile = [](const QString& path, const QByteArray& bytes)
	{
		QDir().mkpath(QFileInfo(path).absolutePath());
		QFile output(path);
		QVERIFY(output.open(QIODevice::WriteOnly));
		output.write(bytes);
	};
	writeFile(
		QDir(runtimeRoot)
			.filePath(
#ifdef Q_OS_WIN
				QStringLiteral("python.exe")
#else
				QStringLiteral("bin/python")
#endif
			),
		"stub"
	);
	writeFile(QDir(runtimeRoot).filePath(QStringLiteral("worker.py")), "worker");
	writeFile(
		QDir(runtimeRoot).filePath(QStringLiteral("runtime.json")),
		QByteArrayLiteral("{\"version\":\"test-1\"}")
	);
	QJsonObject modelFile;
	modelFile.insert(QStringLiteral("path"), QStringLiteral("model.bin"));
	modelFile.insert(QStringLiteral("url"), QStringLiteral("file:///missing/model.bin"));
	modelFile.insert(QStringLiteral("size"), 1);
	modelFile.insert(
		QStringLiteral("sha256"),
		QStringLiteral("0000000000000000000000000000000000000000000000000000000000000000")
	);
	QJsonObject model;
	model.insert(QStringLiteral("id"), QStringLiteral("small"));
	model.insert(QStringLiteral("displayName"), QStringLiteral("Tiny"));
	model.insert(QStringLiteral("revision"), QStringLiteral("rev-1"));
	model.insert(QStringLiteral("files"), QJsonArray{modelFile});
	QJsonObject manifest;
	manifest.insert(QStringLiteral("format"), QStringLiteral("playtest-deck-model-manifest"));
	manifest.insert(QStringLiteral("version"), 1);
	manifest.insert(QStringLiteral("models"), QJsonArray{model});
	const QString manifestPath = root.filePath(QStringLiteral("model-manifest.json"));
	writeFile(manifestPath, QJsonDocument(manifest).toJson());
	deck::SpeechModelManager modelManager(
		root.filePath(QStringLiteral("model cache")), manifestPath
	);
	deck::SpeechSetupController setup(&store, &modelManager);
	setup.setApplicationDirectory(appDir);
	setup.setWorkingDirectory(root.filePath(QStringLiteral("unrelated working directory")));
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::RuntimeReadyModelAbsent);

	DiagnosticsDialog dialog(&store, &setup, {}, {}, nullptr);
	QString workerText;
	for (QLabel* label : dialog.findChildren<QLabel*>())
	{
		if (label->text().contains(QStringLiteral("State: model-absent")))
		{
			workerText = label->text();
		}
	}
	QVERIFY2(
		workerText.contains(QStringLiteral("installed runtime test-1")), qPrintable(workerText)
	);
	QVERIFY(!workerText.contains(QStringLiteral("-m venv")));
	QPlainTextEdit* details =
		dialog.findChild<QPlainTextEdit*>(QStringLiteral("diagnosticsTechnicalDetails"));
	QVERIFY(details);
	QVERIFY(details->isHidden());
	QToolButton* toggle =
		dialog.findChild<QToolButton*>(QStringLiteral("diagnosticsDetailsToggle"));
	QVERIFY(toggle);
	toggle->setChecked(true);
	QVERIFY(!details->isHidden());
	QVERIFY(details->toPlainText().contains(QStringLiteral("Probe invocation")));
	QVERIFY(!details->toPlainText().contains(QStringLiteral("-m venv")));
	QLabel* workerResult = dialog.findChild<QLabel*>(QStringLiteral("diagnosticsWorkerResult"));
	QVERIFY(workerResult);
	dialog.checkWorker();
	QVERIFY(workerResult->text().contains(QStringLiteral("not installed")));

	const QString damagedPath = root.filePath(QStringLiteral("model cache/small-rev-1/model.bin"));
	writeFile(damagedPath, "wrong-size");
	setup.refresh();
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::Failed);
	QPushButton* restore =
		dialog.findChild<QPushButton*>(QStringLiteral("diagnosticsRestoreModel"));
	QVERIFY(restore);
	QVERIFY2(
		!restore->isHidden(),
		qPrintable(
			setup.modelStatus().stateName() + QStringLiteral(" | ") + setup.summary() +
			QStringLiteral(" | ") + setup.modelStatus().m_directory
		)
	);
	QVERIFY(details->toPlainText().contains(QStringLiteral("damaged or incomplete")));
	dialog.checkWorker();
	QVERIFY(workerResult->text().contains(QStringLiteral("Restore installation")));
}
void InstanceTest::diagnosticsReportsDevelopmentRuntimeAndRecovery()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QDir root(temporary.path());
	QJsonObject project;
	project.insert(QStringLiteral("label"), QStringLiteral("Demo"));
	QJsonObject projects;
	projects.insert(QStringLiteral("demo"), project);
	QJsonObject recording;
	recording.insert(QStringLiteral("maxSeconds"), 30);
	QJsonObject whisper;
	whisper.insert(QStringLiteral("model"), QStringLiteral("small"));
	whisper.insert(QStringLiteral("device"), QStringLiteral("cpu"));
	whisper.insert(QStringLiteral("computeType"), QStringLiteral("int8"));
	QJsonObject config;
	config.insert(QStringLiteral("outputDir"), QStringLiteral("sessions"));
	config.insert(QStringLiteral("projects"), projects);
	config.insert(QStringLiteral("recording"), recording);
	config.insert(QStringLiteral("whisper"), whisper);
	const QString configPath = root.filePath(QStringLiteral("config.json"));
	QFile configFile(configPath);
	QVERIFY(configFile.open(QIODevice::WriteOnly));
	configFile.write(QJsonDocument(config).toJson());
	configFile.close();
	deck::ProjectStore store;
	QString error;
	QVERIFY2(store.load(configPath, &error), qPrintable(error));

	const QString sourceDir = root.filePath(QStringLiteral("source checkout"));
	const QString buildDir = root.filePath(QStringLiteral("build tree"));
	const QString appDir = QDir(buildDir).filePath(QStringLiteral("native/Debug"));
	const QString shareDir = QDir(buildDir).filePath(QStringLiteral("share/playtest-deck"));
	const QString runtimeRoot = QDir(buildDir).filePath(QStringLiteral("worker-runtime"));
	QDir().mkpath(appDir);
	const auto writeFile = [](const QString& path, const QByteArray& bytes)
	{
		QDir().mkpath(QFileInfo(path).absolutePath());
		QFile output(path);
		QVERIFY(output.open(QIODevice::WriteOnly));
		output.write(bytes);
	};
	QJsonObject marker;
	marker.insert(QStringLiteral("format"), QStringLiteral("playtest-deck-development-layout"));
	marker.insert(QStringLiteral("version"), 1);
	marker.insert(QStringLiteral("sourceDirectory"), sourceDir);
	marker.insert(QStringLiteral("buildDirectory"), buildDir);
	marker.insert(QStringLiteral("runtimeDirectory"), runtimeRoot);
	writeFile(
		QDir(shareDir).filePath(QStringLiteral("development-layout.json")),
		QJsonDocument(marker).toJson()
	);
	writeFile(QDir(shareDir).filePath(QStringLiteral("worker.py")), "worker");
	QJsonObject modelFile;
	modelFile.insert(QStringLiteral("path"), QStringLiteral("model.bin"));
	modelFile.insert(QStringLiteral("url"), QStringLiteral("file:///missing/model.bin"));
	modelFile.insert(QStringLiteral("size"), 1);
	modelFile.insert(
		QStringLiteral("sha256"),
		QStringLiteral("0000000000000000000000000000000000000000000000000000000000000000")
	);
	QJsonObject model;
	model.insert(QStringLiteral("id"), QStringLiteral("small"));
	model.insert(QStringLiteral("displayName"), QStringLiteral("Tiny"));
	model.insert(QStringLiteral("revision"), QStringLiteral("rev-1"));
	model.insert(QStringLiteral("files"), QJsonArray{modelFile});
	QJsonObject manifest;
	manifest.insert(QStringLiteral("format"), QStringLiteral("playtest-deck-model-manifest"));
	manifest.insert(QStringLiteral("version"), 1);
	manifest.insert(QStringLiteral("models"), QJsonArray{model});
	writeFile(
		QDir(shareDir).filePath(QStringLiteral("model-manifest.json")),
		QJsonDocument(manifest).toJson()
	);
	writeFile(
		QDir(runtimeRoot)
			.filePath(
#ifdef Q_OS_WIN
				QStringLiteral("python.exe")
#else
				QStringLiteral("bin/python")
#endif
			),
		"stub"
	);
	writeFile(QDir(runtimeRoot).filePath(QStringLiteral("worker.py")), "worker");
	writeFile(
		QDir(runtimeRoot).filePath(QStringLiteral("runtime.json")),
		QByteArrayLiteral("{\"version\":\"dev-1\"}")
	);

	deck::SpeechModelManager modelManager(
		root.filePath(QStringLiteral("model cache")),
		deck::SpeechRuntimeResolver::defaultModelManifestPath(appDir)
	);
	deck::SpeechSetupController setup(&store, &modelManager);
	setup.setApplicationDirectory(appDir);
	setup.setWorkingDirectory(root.filePath(QStringLiteral("unrelated working directory")));
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::RuntimeReadyModelAbsent);

	DiagnosticsDialog dialog(&store, &setup, {}, {}, nullptr);
	QString workerText;
	for (QLabel* label : dialog.findChildren<QLabel*>())
	{
		if (label->text().contains(QStringLiteral("State: model-absent")))
		{
			workerText = label->text();
		}
	}
	QVERIFY2(
		workerText.contains(QStringLiteral("Runtime discovery: development-private-runtime")),
		qPrintable(workerText)
	);
	QVERIFY2(
		workerText.contains(QStringLiteral("Missing components: speech fixture")),
		qPrintable(workerText)
	);
	QVERIFY2(workerText.contains(QStringLiteral("Recovery command:")), qPrintable(workerText));
	QVERIFY2(
		workerText.contains(QStringLiteral("setup-development-runtime")), qPrintable(workerText)
	);
	QPlainTextEdit* details =
		dialog.findChild<QPlainTextEdit*>(QStringLiteral("diagnosticsTechnicalDetails"));
	QVERIFY(details);
	QVERIFY(details->toPlainText().contains(
		QStringLiteral("Worker runtime discovery: development-private-runtime")
	));
	QVERIFY(details->toPlainText().contains(
		QStringLiteral("Missing runtime components: speech fixture")
	));
	QVERIFY(details->toPlainText().contains(QStringLiteral("Recovery command:")));
}

QTEST_MAIN(InstanceTest)
