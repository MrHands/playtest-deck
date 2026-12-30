#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUuid>

#include "clitest.hpp"
#include "commandline.hpp"
#include "commandrouter.hpp"
#include "launchergenerator.hpp"
#include "localcommandclient.hpp"
#include "localcommandserver.hpp"
#include "projectstore.hpp"
#include "sessioncontroller.hpp"
#include "sessionstore.hpp"
#include "shortcutmanager.hpp"
#include "startupmanager.hpp"

namespace
{
	struct ProcessResult
	{
		bool m_started = false;
		bool m_finished = false;
		int m_exitCode = -1;
		QByteArray m_stdout;
		QByteArray m_stderr;
	};

	ProcessResult runProcess(
		const QString& program,
		const QStringList& arguments,
		const QString& workingDirectory,
		const QProcessEnvironment& environment,
		int timeoutMs = 5000
	)
	{
		ProcessResult result;
		QProcess process;
		process.setProgram(program);
		process.setArguments(arguments);
		process.setWorkingDirectory(workingDirectory);
		process.setProcessEnvironment(environment);
		process.start();
		result.m_started = process.waitForStarted(timeoutMs);
		if (!result.m_started)
		{
			result.m_stderr = process.errorString().toUtf8();
			return result;
		}
		QElapsedTimer timer;
		timer.start();
		while (process.state() != QProcess::NotRunning && timer.elapsed() < timeoutMs)
		{
			QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
			process.waitForFinished(10);
		}
		if (process.state() == QProcess::NotRunning)
		{
			result.m_finished = true;
			result.m_exitCode = process.exitCode();
		}
		else
		{
			process.kill();
			process.waitForFinished(1000);
		}
		result.m_stdout = process.readAllStandardOutput();
		result.m_stderr = process.readAllStandardError();
		return result;
	}

	bool copyExecutable(const QString& source, const QString& destination)
	{
		if (!QFile::copy(source, destination))
		{
			return false;
		}
		QFile::setPermissions(
			destination,
			QFile::permissions(source) | QFileDevice::ExeOwner | QFileDevice::ExeGroup |
				QFileDevice::ExeOther
		);
		return true;
	}

	struct CliFixture
	{
		CliFixture()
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
			const QString configPath =
				QDir(m_temporary.path()).filePath(QStringLiteral("config.json"));
			QFile file(configPath);
			file.open(QIODevice::WriteOnly);
			file.write(QJsonDocument(config).toJson());
			file.close();
			QString error;
			m_valid = m_projectsStore.load(configPath, &error);
			QVERIFY2(m_valid, qPrintable(error));
			QVERIFY2(
				m_store.setOutputDirectory(m_projectsStore.outputDirectory(), &error),
				qPrintable(error)
			);
			QVERIFY2(m_store.acquireWriterLock(&error), qPrintable(error));
			QVERIFY2(
				m_store.recover(QStringLiteral("2026-12-28T00:00:00.000Z"), &error),
				qPrintable(error)
			);
			m_controller = std::make_unique<deck::SessionController>(&m_projectsStore, &m_store);
			m_controller->setClock(
				[]()
				{
					return QDateTime::fromString(
						QStringLiteral("2026-12-28T01:00:00.000Z"), Qt::ISODateWithMs
					);
				},
				[]()
				{
					return QStringLiteral("2026-12-28");
				}
			);
		}

		QTemporaryDir m_temporary;
		deck::ProjectStore m_projectsStore;
		deck::SessionStore m_store;
		std::unique_ptr<deck::SessionController> m_controller;
		bool m_valid = false;
	};
} // namespace

void CliTest::commandLineParsesCommandsAndPreservesAliases()
{
	const auto start = deck::CommandLine::parse({QStringLiteral("start"), QStringLiteral("demo")});
	QVERIFY(start.m_valid);
	QCOMPARE(start.m_request.value(QStringLiteral("command")).toString(), QStringLiteral("start"));
	QCOMPARE(start.m_request.value(QStringLiteral("project")).toString(), QStringLiteral("demo"));
	const auto startAlias = deck::CommandLine::parse({QStringLiteral("start-demo")});
	QVERIFY(startAlias.m_valid);
	QCOMPARE(
		startAlias.m_request.value(QStringLiteral("command")).toString(), QStringLiteral("start")
	);
	QCOMPARE(
		startAlias.m_request.value(QStringLiteral("project")).toString(), QStringLiteral("demo")
	);
	const auto capture = deck::CommandLine::parse({QStringLiteral("capture")});
	QCOMPARE(
		capture.m_request.value(QStringLiteral("command")).toString(), QStringLiteral("screenshot")
	);
	const auto love = deck::CommandLine::parse({QStringLiteral("love")});
	QCOMPARE(
		love.m_request.value(QStringLiteral("command")).toString(), QStringLiteral("positive")
	);
	const auto end = deck::CommandLine::parse({QStringLiteral("end-test")});
	QCOMPARE(end.m_request.value(QStringLiteral("command")).toString(), QStringLiteral("end"));
	const auto note = deck::CommandLine::parse({QStringLiteral("dictate")});
	QVERIFY(note.m_valid);
	QCOMPARE(note.m_request.value(QStringLiteral("command")).toString(), QStringLiteral("dictate"));
	QVERIFY(!note.m_request.contains(QStringLiteral("fieldId")));
	const auto field = deck::CommandLine::parse(
		{QStringLiteral("dictate"),
		 QStringLiteral("--draft"),
		 QStringLiteral("draft-001"),
		 QStringLiteral("--field"),
		 QStringLiteral("comments"),
		 QStringLiteral("--position"),
		 QStringLiteral("4")}
	);
	QVERIFY(field.m_valid);
	QCOMPARE(
		field.m_request.value(QStringLiteral("command")).toString(), QStringLiteral("dictate")
	);
	QCOMPARE(
		field.m_request.value(QStringLiteral("draftId")).toString(), QStringLiteral("draft-001")
	);
	QCOMPARE(
		field.m_request.value(QStringLiteral("fieldId")).toString(), QStringLiteral("comments")
	);
	QCOMPARE(field.m_request.value(QStringLiteral("insertionPosition")).toInt(), 4);
	const auto retry = deck::CommandLine::parse(
		{QStringLiteral("--request-id"),
		 QStringLiteral("same-id"),
		 QStringLiteral("retry"),
		 QStringLiteral("demo"),
		 QStringLiteral("2026-12-28-001"),
		 QStringLiteral("001")}
	);
	QVERIFY(retry.m_valid);
	QCOMPARE(retry.m_request.value(QStringLiteral("id")).toString(), QStringLiteral("same-id"));
	QCOMPARE(retry.m_request.value(QStringLiteral("command")).toString(), QStringLiteral("retry"));
	QCOMPARE(retry.m_request.value(QStringLiteral("project")).toString(), QStringLiteral("demo"));
	QCOMPARE(
		retry.m_request.value(QStringLiteral("sessionId")).toString(),
		QStringLiteral("2026-12-28-001")
	);
	QCOMPARE(
		retry.m_request.value(QStringLiteral("observationId")).toString(), QStringLiteral("001")
	);
	for (const QString& command :
		 {QStringLiteral("show"),
		  QStringLiteral("hide"),
		  QStringLiteral("status"),
		  QStringLiteral("report"),
		  QStringLiteral("screenshot"),
		  QStringLiteral("draw"),
		  QStringLiteral("bookmark"),
		  QStringLiteral("bug"),
		  QStringLiteral("positive"),
		  QStringLiteral("end")})
	{
		const auto parsed = deck::CommandLine::parse({command});
		QVERIFY2(parsed.m_valid, qPrintable(command));
		QCOMPARE(parsed.m_request.value(QStringLiteral("command")).toString(), command);
	}
}

void CliTest::commandLineRejectsMalformedInput()
{
	QVERIFY(!deck::CommandLine::parse({}).m_valid);
	QCOMPARE(deck::CommandLine::parse({}).m_exitCode, 2);
	QVERIFY(!deck::CommandLine::parse({QStringLiteral("bogus")}).m_valid);
	QVERIFY(!deck::CommandLine::parse({QStringLiteral("start")}).m_valid);
	QVERIFY(!deck::CommandLine::parse(
				 {QStringLiteral("start"), QStringLiteral("demo"), QStringLiteral("extra")}
	)
				 .m_valid);
	QVERIFY(!deck::CommandLine::parse({QStringLiteral("retry"), QStringLiteral("demo")}).m_valid);
	QVERIFY(!deck::CommandLine::parse(
				 {QStringLiteral("report"), QStringLiteral("--executable"), QStringLiteral("calc")}
	)
				 .m_valid);
	QVERIFY(!deck::CommandLine::parse(
				 {QStringLiteral("dictate"), QStringLiteral("--position"), QStringLiteral("-1")}
	)
				 .m_valid);
	QVERIFY(!deck::CommandLine::parse({QStringLiteral("--request-id")}).m_valid);
}

void CliTest::commandRouterRoutesThroughControllerAndServesStatus()
{
	CliFixture fixture;
	deck::CommandRouter router(fixture.m_controller.get());
	QJsonObject request;
	request.insert(QStringLiteral("id"), QStringLiteral("start-1"));
	request.insert(QStringLiteral("command"), QStringLiteral("start"));
	request.insert(QStringLiteral("project"), QStringLiteral("demo"));
	const QJsonObject started = router.handle(request);
	QVERIFY(started.value(QStringLiteral("accepted")).toBool());
	QCOMPARE(started.value(QStringLiteral("status")).toString(), QStringLiteral("active"));
	QCOMPARE(fixture.m_controller->activeSession()->m_id, QStringLiteral("2026-12-28-001"));

	QJsonObject statusRequest;
	statusRequest.insert(QStringLiteral("id"), QStringLiteral("status-1"));
	statusRequest.insert(QStringLiteral("command"), QStringLiteral("status"));
	const QJsonObject status = router.handle(statusRequest);
	QVERIFY(status.value(QStringLiteral("accepted")).toBool());
	QVERIFY(status.value(QStringLiteral("active")).isObject());
	QCOMPARE(
		status.value(QStringLiteral("active")).toObject().value(QStringLiteral("id")).toString(),
		QStringLiteral("2026-12-28-001")
	);

	QJsonObject noteRequest;
	noteRequest.insert(QStringLiteral("id"), QStringLiteral("note-1"));
	noteRequest.insert(QStringLiteral("command"), QStringLiteral("dictate"));
	const QJsonObject note = router.handle(noteRequest);
	QVERIFY(note.value(QStringLiteral("accepted")).toBool());
	QCOMPARE(note.value(QStringLiteral("recording")).toBool(), true);
	QCOMPARE(fixture.m_controller->activeSession()->m_observations.size(), 1);

	QJsonObject positiveRequest;
	positiveRequest.insert(QStringLiteral("id"), QStringLiteral("love-1"));
	positiveRequest.insert(QStringLiteral("command"), QStringLiteral("love"));
	const QJsonObject positive = router.handle(positiveRequest);
	QVERIFY(positive.value(QStringLiteral("accepted")).toBool());
	QCOMPARE(positive.value(QStringLiteral("recording")).toBool(), false);

	QJsonObject unknown;
	unknown.insert(QStringLiteral("id"), QStringLiteral("unknown-1"));
	unknown.insert(QStringLiteral("command"), QStringLiteral("definitely-unknown"));
	const QJsonObject unknownResponse = router.handle(unknown);
	QVERIFY(!unknownResponse.value(QStringLiteral("accepted")).toBool());
	QCOMPARE(unknownResponse.value(QStringLiteral("statusCode")).toInt(), 400);

	QJsonObject invalidProject;
	invalidProject.insert(QStringLiteral("id"), QStringLiteral("bad-project-1"));
	invalidProject.insert(QStringLiteral("command"), QStringLiteral("start"));
	invalidProject.insert(QStringLiteral("project"), QStringLiteral("../bad"));
	const QJsonObject invalidResponse = router.handle(invalidProject);
	QVERIFY(!invalidResponse.value(QStringLiteral("accepted")).toBool());
	QCOMPARE(invalidResponse.value(QStringLiteral("statusCode")).toInt(), 400);

	QJsonObject reportRequest;
	reportRequest.insert(QStringLiteral("id"), QStringLiteral("report-1"));
	reportRequest.insert(QStringLiteral("command"), QStringLiteral("report"));
	QJsonObject report = router.handle(reportRequest);
	QVERIFY(!report.value(QStringLiteral("accepted")).toBool());
	QVERIFY(
		report.value(QStringLiteral("error")).toString().contains(QStringLiteral("not available"))
	);
	router.setReportHandler(
		[]()
		{
			QJsonObject payload;
			payload.insert(QStringLiteral("report"), QStringLiteral("/tmp/REPORT.md"));
			return payload;
		}
	);
	report = router.handle(reportRequest);
	QVERIFY(report.value(QStringLiteral("accepted")).toBool());
	QCOMPARE(report.value(QStringLiteral("report")).toString(), QStringLiteral("/tmp/REPORT.md"));

	deck::LocalCommandServer server;
	server.setEndpointName(
		QStringLiteral("playtest-deck-cli-test-") +
		QUuid::createUuid().toString(QUuid::WithoutBraces)
	);
	QString error;
	QVERIFY2(server.listen(&error), qPrintable(error));
	server.setHandler(
		[&router](const QJsonObject& value)
		{
			return router.handle(value);
		}
	);
	deck::LocalCommandClient client;
	client.setEndpointName(server.endpointName());
	QJsonObject endRequest;
	endRequest.insert(QStringLiteral("id"), QStringLiteral("end-1"));
	endRequest.insert(QStringLiteral("command"), QStringLiteral("end"));
	const QJsonObject ended = client.sendRequest(endRequest, 2000);
	QVERIFY(ended.value(QStringLiteral("accepted")).toBool());
	QCOMPARE(ended.value(QStringLiteral("status")).toString(), QStringLiteral("finalizing"));
	const QJsonObject replay = client.sendRequest(endRequest, 2000);
	QVERIFY(replay.value(QStringLiteral("stale")).toBool());
	server.close();
}

void CliTest::launcherGeneratorWritesRelocatableAbsolutePaths()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QString output =
		QDir(temporary.path()).filePath(QStringLiteral("launchers with space α"));
	const QString cli =
		QDir(temporary.path()).filePath(QStringLiteral("bin dir/playtest deck-cli"));
	QString error;
	QVERIFY2(
		deck::LauncherGenerator::generate(output, cli, QStringLiteral("demo"), &error),
		qPrintable(error)
	);
	const QDir directory(output);
	const auto buttons = deck::LauncherGenerator::buttons(QStringLiteral("demo"));
	QCOMPARE(buttons.size(), 8);
	for (const auto& button : buttons)
	{
		QVERIFY2(
			QFileInfo::exists(directory.filePath(button.m_key + QStringLiteral(".sh"))),
			qPrintable(button.m_key)
		);
		QVERIFY(QFileInfo::exists(directory.filePath(button.m_key + QStringLiteral(".svg"))));
	}
	QVERIFY(QFileInfo::exists(directory.filePath(QStringLiteral("buttons.tsv"))));
	QString startContent;
	{
		QFile startScript(directory.filePath(QStringLiteral("start-demo.sh")));
		QVERIFY(startScript.open(QIODevice::ReadOnly));
		startContent = QString::fromUtf8(startScript.readAll());
	}
	QVERIFY(startContent.contains(QStringLiteral("#!/bin/sh")));
	QVERIFY(startContent.contains(deck::LauncherGenerator::shellQuote(cli)));
	QVERIFY(startContent.contains(QStringLiteral("'start' 'demo'")));
	QString tsvContent;
	{
		QFile tsv(directory.filePath(QStringLiteral("buttons.tsv")));
		QVERIFY(tsv.open(QIODevice::ReadOnly));
		tsvContent = QString::fromUtf8(tsv.readAll());
	}
	const QStringList rows = tsvContent.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
	QCOMPARE(rows.size(), 9);
	QCOMPARE(rows.first(), QStringLiteral("Key\tApp/File\tArguments\tIcon"));
	QCOMPARE(rows.at(1).split(QLatin1Char('\t')).size(), 4);
	bool foundBug = false;
	bool foundReport = false;
	bool foundLegacyBugLabel = false;
	for (int index = 1; index < rows.size(); ++index)
	{
		const QStringList columns = rows.at(index).split(QLatin1Char('\t'));
		QCOMPARE(columns.size(), 4);
		QCOMPARE(columns.at(1), QFileInfo(cli).absoluteFilePath());
		QVERIFY(!columns.at(2).isEmpty());
		QVERIFY(QFileInfo::exists(columns.at(3)));
		if (columns.at(0) == QStringLiteral("bug"))
		{
			foundBug = true;
			QCOMPARE(columns.at(2), QStringLiteral("'bug'"));
		}
		if (columns.at(0) == QStringLiteral("report"))
		{
			foundReport = true;
		}
		if (columns.at(0) == QStringLiteral("record-bug"))
		{
			foundLegacyBugLabel = true;
		}
	}
	QVERIFY(foundBug);
	QVERIFY(foundReport);
	QVERIFY(!foundLegacyBugLabel);
	const QString movedCli =
		QDir(temporary.path()).filePath(QStringLiteral("moved ñ/playtest-deck-cli"));
	QVERIFY2(
		deck::LauncherGenerator::generate(output, movedCli, QStringLiteral("demo"), &error),
		qPrintable(error)
	);
	QFile updated(directory.filePath(QStringLiteral("start-demo.sh")));
	QVERIFY(updated.open(QIODevice::ReadOnly));
	const QString updatedContent = QString::fromUtf8(updated.readAll());
	updated.close();
	QVERIFY(updatedContent.contains(deck::LauncherGenerator::shellQuote(movedCli)));
	QVERIFY(!deck::LauncherGenerator::generate(output, movedCli, QStringLiteral("../bad"), &error));
	QVERIFY(!error.isEmpty());
	QVERIFY(
		deck::LauncherGenerator::shellQuote(QStringLiteral("a'b c")).startsWith(QLatin1Char('\''))
	);
}

void CliTest::launcherGeneratorIncludesEveryConfiguredProject()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QString output = QDir(temporary.path()).filePath(QStringLiteral("mirabox"));
	const QString cli = QDir(temporary.path()).filePath(QStringLiteral("playtest-deck-cli"));
	QString error;
	QVERIFY2(
		deck::LauncherGenerator::generate(
			output, cli, QStringList{QStringLiteral("demo"), QStringLiteral("second")}, &error
		),
		qPrintable(error)
	);
	const QDir directory(output);
	QVERIFY(QFileInfo::exists(directory.filePath(QStringLiteral("start-demo.sh"))));
	QVERIFY(QFileInfo::exists(directory.filePath(QStringLiteral("start-second.sh"))));
	QVERIFY(!QFileInfo::exists(directory.filePath(QStringLiteral("start-demo.sh.junk"))));
	QFile tsv(directory.filePath(QStringLiteral("buttons.tsv")));
	QVERIFY(tsv.open(QIODevice::ReadOnly));
	const QString tsvContent = QString::fromUtf8(tsv.readAll());
	tsv.close();
	QVERIFY(tsvContent.contains(QStringLiteral("start-demo\t")));
	QVERIFY(tsvContent.contains(QStringLiteral("start-second\t")));
	QVERIFY(tsvContent.contains(QStringLiteral("\t'start' 'demo'\t")));
	QVERIFY(tsvContent.contains(QStringLiteral("\t'start' 'second'\t")));
	QCOMPARE(tsvContent.split(QLatin1Char('\n'), Qt::SkipEmptyParts).size(), 10);
	{
		QFile foreign(directory.filePath(QStringLiteral("start-old.sh")));
		QVERIFY(foreign.open(QIODevice::WriteOnly));
		foreign.write("foreign");
	}
	QVERIFY2(
		deck::LauncherGenerator::generate(output, cli, QStringLiteral("demo"), &error),
		qPrintable(error)
	);
	QVERIFY(!QFileInfo::exists(directory.filePath(QStringLiteral("start-second.sh"))));
	QVERIFY(!QFileInfo::exists(directory.filePath(QStringLiteral("start-second.svg"))));
	QVERIFY(QFileInfo::exists(directory.filePath(QStringLiteral("start-demo.sh"))));
	QVERIFY(QFileInfo::exists(directory.filePath(QStringLiteral("start-old.sh"))));
	QVERIFY(QFileInfo::exists(directory.filePath(QStringLiteral(".playtest-deck-launchers.json"))));
	QVERIFY(!deck::LauncherGenerator::generate(
		output, cli, QStringList{QStringLiteral("demo"), QStringLiteral("../bad")}, &error
	));
	QVERIFY(!deck::LauncherGenerator::generate(output, cli, QStringList{}, &error));
}

void CliTest::cliAndLaunchersWorkFromAnotherDirectoryWithUnicodePaths()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	const QString root = temporary.path();
	const QString installDirectory =
		QDir(root).filePath(QStringLiteral("install path α with space"));
	const QString workingDirectory = QDir(root).filePath(QStringLiteral("working directory β"));
	const QString launcherDirectory = QDir(root).filePath(QStringLiteral("launchers γ with space"));
	QVERIFY(QDir().mkpath(installDirectory));
	QVERIFY(QDir().mkpath(workingDirectory));
	QVERIFY(QDir().mkpath(launcherDirectory));

	const QString cliSource = QStringLiteral(DECK_CLI_EXECUTABLE);
	QVERIFY2(QFileInfo::exists(cliSource), qPrintable(cliSource));
#ifdef Q_OS_WIN
	const QString cliName = QStringLiteral("playtest deck-cli.exe");
#else
	const QString cliName = QStringLiteral("playtest deck-cli");
#endif
	const QString cli = QDir(installDirectory).filePath(cliName);
	QVERIFY(copyExecutable(cliSource, cli));

	deck::LocalCommandServer server;
	server.setEndpointName(
		QStringLiteral("playtest-deck-cli-integration-") +
		QUuid::createUuid().toString(QUuid::WithoutBraces)
	);
	QString error;
	QVERIFY2(server.listen(&error), qPrintable(error));
	QVector<QJsonObject> received;
	server.setHandler(
		[&received](const QJsonObject& request)
		{
			received.append(request);
			QJsonObject response;
			response.insert(QStringLiteral("accepted"), true);
			response.insert(QStringLiteral("command"), request.value(QStringLiteral("command")));
			response.insert(QStringLiteral("project"), request.value(QStringLiteral("project")));
			return response;
		}
	);
	QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
	environment.remove(QStringLiteral("PLAYTEST_DECK_ENDPOINT"));

	ProcessResult status = runProcess(
		cli,
		{QStringLiteral("--endpoint"), server.endpointName(), QStringLiteral("status")},
		workingDirectory,
		environment
	);
	QVERIFY2(status.m_finished, qPrintable(QString::fromUtf8(status.m_stderr)));
	QCOMPARE(status.m_exitCode, 0);
	const QJsonObject statusObject = QJsonDocument::fromJson(status.m_stdout).object();
	QVERIFY(statusObject.value(QStringLiteral("accepted")).toBool());
	QCOMPARE(statusObject.value(QStringLiteral("command")).toString(), QStringLiteral("status"));
	QCOMPARE(received.size(), 1);

	environment.insert(QStringLiteral("PLAYTEST_DECK_ENDPOINT"), server.endpointName());
	const QStringList retryArguments{
		QStringLiteral("--request-id"),
		QStringLiteral("retry-before-timeout"),
		QStringLiteral("start"),
		QStringLiteral("demo")
	};
	const ProcessResult first = runProcess(cli, retryArguments, workingDirectory, environment);
	QVERIFY2(first.m_finished, qPrintable(QString::fromUtf8(first.m_stderr)));
	QCOMPARE(first.m_exitCode, 0);
	const QJsonObject firstObject = QJsonDocument::fromJson(first.m_stdout).object();
	QVERIFY(firstObject.value(QStringLiteral("accepted")).toBool());
	QCOMPARE(
		firstObject.value(QStringLiteral("id")).toString(), QStringLiteral("retry-before-timeout")
	);
	QVERIFY(!firstObject.value(QStringLiteral("stale")).toBool());
	QCOMPARE(received.size(), 2);

	const ProcessResult retried = runProcess(cli, retryArguments, workingDirectory, environment);
	QVERIFY2(retried.m_finished, qPrintable(QString::fromUtf8(retried.m_stderr)));
	QCOMPARE(retried.m_exitCode, 0);
	const QJsonObject retriedObject = QJsonDocument::fromJson(retried.m_stdout).object();
	QVERIFY(retriedObject.value(QStringLiteral("accepted")).toBool());
	QVERIFY(retriedObject.value(QStringLiteral("stale")).toBool());
	QCOMPARE(
		retriedObject.value(QStringLiteral("id")).toString(), QStringLiteral("retry-before-timeout")
	);
	QCOMPARE(received.size(), 2);

	const ProcessResult distinct = runProcess(
		cli,
		{QStringLiteral("--request-id"), QStringLiteral("next-press"), QStringLiteral("dictate")},
		workingDirectory,
		environment
	);
	QVERIFY2(distinct.m_finished, qPrintable(QString::fromUtf8(distinct.m_stderr)));
	QCOMPARE(distinct.m_exitCode, 0);
	const QJsonObject distinctObject = QJsonDocument::fromJson(distinct.m_stdout).object();
	QVERIFY(distinctObject.value(QStringLiteral("accepted")).toBool());
	QVERIFY(!distinctObject.value(QStringLiteral("stale")).toBool());
	QCOMPARE(distinctObject.value(QStringLiteral("id")).toString(), QStringLiteral("next-press"));
	QCOMPARE(received.size(), 3);

	const ProcessResult malformed =
		runProcess(cli, {QStringLiteral("not-a-command")}, workingDirectory, environment);
	QVERIFY(malformed.m_finished);
	QCOMPARE(malformed.m_exitCode, 2);
	QCOMPARE(received.size(), 3);

#ifndef Q_OS_WIN
	QVERIFY2(
		deck::LauncherGenerator::generate(launcherDirectory, cli, QStringLiteral("demo"), &error),
		qPrintable(error)
	);
	const ProcessResult started = runProcess(
		QDir(launcherDirectory).filePath(QStringLiteral("start-demo.sh")),
		{},
		workingDirectory,
		environment
	);
	QVERIFY2(started.m_finished, qPrintable(QString::fromUtf8(started.m_stderr)));
	QCOMPARE(started.m_exitCode, 0);
	const QJsonObject startedObject = QJsonDocument::fromJson(started.m_stdout).object();
	QVERIFY(startedObject.value(QStringLiteral("accepted")).toBool());
	QCOMPARE(received.last().value(QStringLiteral("command")).toString(), QStringLiteral("start"));
	QCOMPARE(received.last().value(QStringLiteral("project")).toString(), QStringLiteral("demo"));
	QCOMPARE(received.size(), 4);
	const QString firstWrapperId = received.last().value(QStringLiteral("id")).toString();
	QVERIFY(!firstWrapperId.isEmpty());

	const ProcessResult captured = runProcess(
		QDir(launcherDirectory).filePath(QStringLiteral("capture.sh")),
		{},
		workingDirectory,
		environment
	);
	QVERIFY2(captured.m_finished, qPrintable(QString::fromUtf8(captured.m_stderr)));
	QCOMPARE(captured.m_exitCode, 0);
	QCOMPARE(
		received.last().value(QStringLiteral("command")).toString(), QStringLiteral("screenshot")
	);
	QCOMPARE(received.size(), 5);
	const QString secondWrapperId = received.last().value(QStringLiteral("id")).toString();
	QVERIFY(!secondWrapperId.isEmpty());
	QVERIFY(firstWrapperId != secondWrapperId);
#endif

#ifdef DECK_LAUNCHER_EXECUTABLE
	const QString launcherSource = QStringLiteral(DECK_LAUNCHER_EXECUTABLE);
	QVERIFY2(QFileInfo::exists(launcherSource), qPrintable(launcherSource));
#ifdef Q_OS_WIN
	const QString launcherName = QStringLiteral("playtest deck-launcher.exe");
#else
	const QString launcherName = QStringLiteral("playtest deck-launcher");
#endif
	const QString launcher = QDir(installDirectory).filePath(launcherName);
	QVERIFY(copyExecutable(launcherSource, launcher));
	const int beforeLauncher = received.size();
	const ProcessResult launched =
		runProcess(launcher, {QStringLiteral("status")}, workingDirectory, environment);
	QVERIFY2(launched.m_finished, qPrintable(QString::fromUtf8(launched.m_stderr)));
	QCOMPARE(launched.m_exitCode, 0);
	QCOMPARE(received.size(), beforeLauncher + 1);
	QCOMPARE(received.last().value(QStringLiteral("command")).toString(), QStringLiteral("status"));
#endif
	server.close();
}

void CliTest::shortcutManagerReportsVisibleUnavailabilityAndConflicts()
{
	deck::ShortcutManager manager;
	QString error;
	QVERIFY(!manager.addShortcut(QStringLiteral("bad"), QString(), QStringLiteral("show"), &error));
	QVERIFY(!error.isEmpty());
	QCOMPARE(manager.bindings().size(), 1);
	QVERIFY(!manager.bindings().first().m_available);
	QVERIFY(!manager.bindings().first().m_error.isEmpty());
	const QString sequence = QStringLiteral("Ctrl+Alt+Shift+F12");
	const bool first =
		manager.addShortcut(QStringLiteral("first"), sequence, QStringLiteral("capture"), &error);
	if (first)
	{
		QVERIFY(manager.bindings().last().m_available);
	}
	else
	{
		QVERIFY(!manager.bindings().last().m_available);
		QVERIFY(!manager.bindings().last().m_error.isEmpty());
	}
	const bool second =
		manager.addShortcut(QStringLiteral("second"), sequence, QStringLiteral("bug"), &error);
	QVERIFY(!second);
	QVERIFY(manager.bindings().last().m_error.contains(QStringLiteral("conflict")));
	manager.start();
	QCOMPARE(manager.bindings().size(), 3);
	manager.stop();
	manager.removeShortcut(QStringLiteral("first"));
	QCOMPARE(manager.bindings().size(), 2);
	QVERIFY(!manager.addShortcut(
		QStringLiteral("modifier-only"), QStringLiteral("Ctrl"), QStringLiteral("show"), &error
	));
	QVERIFY(!error.isEmpty());
}

void CliTest::startupManagerKeepsOneMechanismAndSupportsRemoval()
{
	QTemporaryDir temporary;
	QVERIFY(temporary.isValid());
	deck::StartupManager manager;
	manager.setTestRoot(temporary.path());
	const QString executable =
		QDir(temporary.path()).filePath(QStringLiteral("bin dir/Playtest Deck"));
	QString error;
	QVERIFY(!manager.setEnabled(true, QStringLiteral("relative/playtest-deck"), &error));
	QVERIFY(!error.isEmpty());

	manager.setMechanism(deck::StartupManager::Mechanism::XdgAutostart);
	QVERIFY2(manager.setEnabled(true, executable, &error), qPrintable(error));
	auto status = manager.status(executable);
	QVERIFY(status.m_enabled);
	QVERIFY(!status.m_conflict);
	QVERIFY(status.m_mechanism.contains(QStringLiteral("XDG")));
	const QString autostart =
		QDir(temporary.path()).filePath(QStringLiteral("config/autostart/playtest-deck.desktop"));
	QVERIFY(QFileInfo::exists(autostart));
	{
		QFile file(autostart);
		QVERIFY(file.open(QIODevice::ReadOnly));
		const QString content = QString::fromUtf8(file.readAll());
		QVERIFY(content.contains(QStringLiteral("--tray")));
		QVERIFY(content.contains(QStringLiteral("Playtest Deck")));
	}

	manager.setMechanism(deck::StartupManager::Mechanism::SystemdUserUnit);
	QVERIFY2(manager.setEnabled(true, executable, &error), qPrintable(error));
	status = manager.status(executable);
	QVERIFY(status.m_enabled);
	QVERIFY(!status.m_conflict);
	QVERIFY(status.m_mechanism.contains(QStringLiteral("systemd")));
	QVERIFY(!QFileInfo::exists(autostart));
	const QString unit = QDir(temporary.path())
							 .filePath(QStringLiteral("config/systemd/user/playtest-deck.service"));
	const QString wants =
		QDir(temporary.path())
			.filePath(QStringLiteral(
				"config/systemd/user/graphical-session.target.wants/playtest-deck.service"
			));
	QVERIFY(QFileInfo::exists(unit));
	QVERIFY(QFileInfo::exists(wants));
	{
		QFile file(unit);
		QVERIFY(file.open(QIODevice::ReadOnly));
		const QString content = QString::fromUtf8(file.readAll());
		QVERIFY(content.contains(QStringLiteral("WantedBy=graphical-session.target")));
		QVERIFY(content.contains(QStringLiteral("--tray")));
		QVERIFY(content.contains(QStringLiteral("Playtest Deck")));
	}

	{
		QFile file(autostart);
		QVERIFY(QDir().mkpath(QFileInfo(autostart).absolutePath()));
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write("[Desktop Entry]\nExec=stale\n");
	}
	status = manager.status(executable);
	QVERIFY(status.m_conflict);
	QVERIFY(status.m_error.contains(QStringLiteral("More than one")));
	QVERIFY2(manager.setEnabled(false, executable, &error), qPrintable(error));
	status = manager.status(executable);
	QVERIFY(!status.m_enabled);
	QVERIFY(!status.m_conflict);
	QVERIFY(!QFileInfo::exists(unit));
	QVERIFY(!QFileInfo::exists(wants));
	QVERIFY(!QFileInfo::exists(autostart));
}

QTEST_MAIN(CliTest)
