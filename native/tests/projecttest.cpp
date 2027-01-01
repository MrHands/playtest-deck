#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QUrl>
#include <QWidget>
#include <memory>

#include "mainwindow.hpp"
#include "projecteditordialog.hpp"
#include "projectmanagerdialog.hpp"
#include "projectstore.hpp"
#include "projecttest.hpp"
#include "sessioncontroller.hpp"
#include "sessionstore.hpp"
#include "speechsettingswidget.hpp"
#include "speechsetup.hpp"

namespace
{
	struct ProjectFixture
	{
		ProjectFixture()
		{
			QJsonObject config;
			config.insert(QStringLiteral("outputDir"), QStringLiteral("sessions"));
			config.insert(QStringLiteral("projects"), QJsonObject());
			QJsonObject recording;
			recording.insert(QStringLiteral("maxSeconds"), 600);
			config.insert(QStringLiteral("recording"), recording);
			QJsonObject whisper;
			whisper.insert(QStringLiteral("device"), QStringLiteral("cpu"));
			config.insert(QStringLiteral("whisper"), whisper);
			const QString path = QDir(m_temporary.path()).filePath(QStringLiteral("config.json"));
			QFile file(path);
			if (file.open(QIODevice::WriteOnly))
			{
				file.write(QJsonDocument(config).toJson());
				file.close();
			}
			const bool loaded = m_projects.load(path, &m_error);
			Q_UNUSED(loaded);
			m_store.setOutputDirectory(m_projects.outputDirectory(), &m_error);
			m_store.acquireWriterLock(&m_error);
			m_store.recover(QStringLiteral("2026-12-30T00:00:00.000Z"), &m_error);
			m_controller = std::make_unique<deck::SessionController>(&m_projects, &m_store);
		}

		QTemporaryDir m_temporary;
		deck::ProjectStore m_projects;
		deck::SessionStore m_store;
		std::unique_ptr<deck::SessionController> m_controller;
		QString m_error;
	};
} // namespace

void ProjectTest::initTestCase()
{
	QVERIFY(m_settingsDirectory.isValid());
	QSettings::setDefaultFormat(QSettings::IniFormat);
	QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDirectory.path());
}

void ProjectTest::editorCreatesValidatesAndClearsBoundary()
{
	ProjectFixture fixture;
	ProjectEditorDialog dialog(&fixture.m_projects, fixture.m_controller.get(), QString());
	auto* label = dialog.findChild<QLineEdit*>(QStringLiteral("projectLabel"));
	auto* id = dialog.findChild<QLineEdit*>(QStringLiteral("projectId"));
	auto* repo = dialog.findChild<QLineEdit*>(QStringLiteral("projectRepo"));
	auto* prompt = dialog.findChild<QPlainTextEdit*>(QStringLiteral("projectPrompt"));
	auto* editEvery = dialog.findChild<QCheckBox*>(QStringLiteral("editEveryScreenshot"));
	auto* warning = dialog.findChild<QLabel*>(QStringLiteral("projectWarning"));
	auto* error = dialog.findChild<QLabel*>(QStringLiteral("projectError"));
	auto* location = dialog.findChild<QLabel*>(QStringLiteral("sessionLocation"));
	auto* boundarySummary = dialog.findChild<QLabel*>(QStringLiteral("boundarySummary"));
	auto* save = dialog.findChild<QPushButton*>(QStringLiteral("saveProject"));
	auto* suggestion = dialog.findChild<QPushButton*>(QStringLiteral("useProjectIdSuggestion"));
	QVERIFY(
		label && id && repo && prompt && editEvery && warning && error && location &&
		boundarySummary && save && suggestion
	);
	QVERIFY(!dialog.findChild<QCheckBox*>(QStringLiteral("clearCaptureBoundary")));

	label->setText(QStringLiteral("Café Game 2"));
	QCOMPARE(id->text(), QStringLiteral("caf-game-2"));
	repo->setText(QDir(fixture.m_temporary.path()).filePath(QStringLiteral("missing-repo")));
	QVERIFY(!warning->text().isEmpty());
	QVERIFY(warning->text().contains(QStringLiteral("not found")));
	prompt->setPlainText(QStringLiteral("vocabulary prompt"));
	editEvery->setChecked(true);
	QVERIFY(location->text().contains(QStringLiteral("caf-game-2")));
	QVERIFY(boundarySummary->text().contains(QStringLiteral("No saved capture area")));
	QVERIFY(boundarySummary->text().contains(QStringLiteral("Set capture area")));

	save->click();
	QCOMPARE(dialog.result(), static_cast<int>(QDialog::Accepted));
	const auto created = fixture.m_projects.project(QStringLiteral("caf-game-2"));
	QVERIFY(created.has_value());
	QCOMPARE(created->m_label, QStringLiteral("Café Game 2"));
	QCOMPARE(created->m_prompt, QStringLiteral("vocabulary prompt"));
	QVERIFY(created->m_repo.endsWith(QStringLiteral("missing-repo")));
	QSettings settings;
	QVERIFY(settings.value(QStringLiteral("editEveryScreenshot/caf-game-2"), false).toBool());

	ProjectEditorDialog duplicateDialog(&fixture.m_projects, fixture.m_controller.get(), QString());
	auto* duplicateLabel = duplicateDialog.findChild<QLineEdit*>(QStringLiteral("projectLabel"));
	auto* duplicateId = duplicateDialog.findChild<QLineEdit*>(QStringLiteral("projectId"));
	auto* duplicateError = duplicateDialog.findChild<QLabel*>(QStringLiteral("projectError"));
	auto* duplicateSave = duplicateDialog.findChild<QPushButton*>(QStringLiteral("saveProject"));
	auto* duplicateSuggestion =
		duplicateDialog.findChild<QPushButton*>(QStringLiteral("useProjectIdSuggestion"));
	duplicateLabel->setText(QStringLiteral("Café Game 2"));
	QCOMPARE(duplicateId->text(), QStringLiteral("caf-game-2"));
	duplicateSave->click();
	QVERIFY(duplicateDialog.result() != static_cast<int>(QDialog::Accepted));
	QVERIFY(duplicateError->text().contains(QStringLiteral("already exists")));
	QVERIFY(duplicateError->text().contains(QStringLiteral("Suggested ID: caf-game-2-2")));
	QVERIFY(!duplicateSuggestion->isHidden());
	duplicateSuggestion->click();
	QCOMPARE(duplicateId->text(), QStringLiteral("caf-game-2-2"));
	duplicateSave->click();
	QCOMPARE(duplicateDialog.result(), static_cast<int>(QDialog::Accepted));
	QVERIFY(fixture.m_projects.project(QStringLiteral("caf-game-2-2")).has_value());

	deck::CaptureBoundaryConfig boundary;
	boundary.m_sourceKind = QStringLiteral("window");
	boundary.m_sourceHint = QStringLiteral("Test Window");
	boundary.m_pixelWidth = 800;
	boundary.m_pixelHeight = 600;
	boundary.m_rectangle = QRect(0, 0, 400, 300);
	fixture.m_projects.setBoundary(QStringLiteral("caf-game-2"), boundary);
	QString saveError;
	QVERIFY2(fixture.m_projects.save(&saveError), qPrintable(saveError));

	ProjectEditorDialog editDialog(
		&fixture.m_projects, fixture.m_controller.get(), QStringLiteral("caf-game-2")
	);
	auto* editSummary = editDialog.findChild<QLabel*>(QStringLiteral("boundarySummary"));
	auto* editSave = editDialog.findChild<QPushButton*>(QStringLiteral("saveProject"));
	QVERIFY(editSummary->text().contains(QStringLiteral("Test Window")));
	QVERIFY(editSummary->text().contains(QStringLiteral("Clear area")));
	QVERIFY(!editDialog.findChild<QCheckBox*>(QStringLiteral("clearCaptureBoundary")));
	QSignalSpy changedSpy(fixture.m_controller.get(), &deck::SessionController::projectsChanged);
	editSave->click();
	QCOMPARE(editDialog.result(), static_cast<int>(QDialog::Accepted));
	QCOMPARE(changedSpy.count(), 0);
	QVERIFY(fixture.m_projects.boundary(QStringLiteral("caf-game-2")).has_value());
	QString clearError;
	QVERIFY(fixture.m_controller->clearProjectBoundary(
		QStringLiteral("caf-game-2"), &clearError
	));
	QVERIFY(!fixture.m_projects.boundary(QStringLiteral("caf-game-2")).has_value());
}

void ProjectTest::mainWindowEmptyStateAndProjectSelection()
{
	ProjectFixture fixture;
	MainWindow window(&fixture.m_projects, fixture.m_controller.get());
	window.setCapabilities(true, true, true, true);
	auto* combo = window.findChild<QComboBox*>(QStringLiteral("projectSelector"));
	auto* emptyState = window.findChild<QWidget*>(QStringLiteral("emptyProjectsState"));
	auto* createFirst = window.findChild<QPushButton*>(QStringLiteral("createFirstProject"));
	auto* importConfig = window.findChild<QPushButton*>(QStringLiteral("importExistingConfig"));
	auto* manage = window.findChild<QPushButton*>(QStringLiteral("manageProjects"));
	auto* edit = window.findChild<QPushButton*>(QStringLiteral("editProject"));
	auto* area = window.findChild<QPushButton*>(QStringLiteral("captureAreaButton"));
	auto* clearArea = window.findChild<QPushButton*>(QStringLiteral("clearCaptureArea"));
	auto* start = window.findChild<QPushButton*>(QStringLiteral("startSession"));
	auto* review = window.findChild<QPushButton*>(QStringLiteral("reviewSessions"));
	QVERIFY(combo && emptyState && createFirst && importConfig && manage && edit && area &&
			clearArea && start && review);
	QCOMPARE(combo->count(), 0);
	QVERIFY(!emptyState->isHidden());
	QVERIFY(!start->isEnabled());
	QVERIFY(!edit->isEnabled());
	QVERIFY(!area->isEnabled());
	QVERIFY(!clearArea->isEnabled());
	QVERIFY(review->isEnabled());
	QVERIFY(createFirst->isEnabled());
	QVERIFY(importConfig->isEnabled());
	QVERIFY(manage->isEnabled());

	deck::ProjectConfig project;
	project.m_id = QStringLiteral("demo");
	project.m_label = QStringLiteral("Demo");
	QVERIFY(fixture.m_controller->createProject(project).m_accepted);
	QCOMPARE(combo->count(), 1);
	QCOMPARE(combo->currentData().toString(), QStringLiteral("demo"));
	QVERIFY(emptyState->isHidden());
	QVERIFY(start->isEnabled());
	QVERIFY(edit->isEnabled());
	QVERIFY(area->isEnabled());
	QSettings settings;
	QCOMPARE(settings.value(QStringLiteral("lastProjectId")).toString(), QStringLiteral("demo"));

	QVERIFY(fixture.m_controller->removeProject(QStringLiteral("demo")).m_accepted);
	QCOMPARE(combo->count(), 0);
	QVERIFY(!emptyState->isHidden());
	QVERIFY(!start->isEnabled());
	QVERIFY(!edit->isEnabled());
	QVERIFY(!area->isEnabled());
	QVERIFY(review->isEnabled());
}

void ProjectTest::mainWindowCaptureAreaControls()
{
	ProjectFixture fixture;
	deck::ProjectConfig project;
	project.m_id = QStringLiteral("demo");
	project.m_label = QStringLiteral("Demo");
	QVERIFY(fixture.m_controller->createProject(project).m_accepted);
	MainWindow window(&fixture.m_projects, fixture.m_controller.get());
	window.setCapabilities(true, true, true, true);
	auto* area = window.findChild<QPushButton*>(QStringLiteral("captureAreaButton"));
	auto* summary = window.findChild<QLabel*>(QStringLiteral("captureAreaSummary"));
	auto* clear = window.findChild<QPushButton*>(QStringLiteral("clearCaptureArea"));
	auto* retry = window.findChild<QPushButton*>(QStringLiteral("retryCaptureArea"));
	QVERIFY(area && summary && clear && retry);
	QCOMPARE(area->text(), QStringLiteral("Set capture area…"));
	QVERIFY(summary->property("fullText").toString().contains(QStringLiteral("Choose an area")));
	QVERIFY(area->isEnabled());
	QVERIFY(!clear->isEnabled());
	QVERIFY(retry->isHidden());

	deck::CaptureBoundaryConfig boundary;
	boundary.m_sourceKind = QStringLiteral("window");
	boundary.m_sourceHint = QStringLiteral(
		"A very long Firefox window title that should be truncated in the summary"
	);
	boundary.m_pixelWidth = 1920;
	boundary.m_pixelHeight = 1080;
	boundary.m_scale = 1.5;
	boundary.m_rectangle = QRect(0, 0, 1920, 1080);
	boundary.m_fullWindow = true;
	QString error;
	QVERIFY2(
		fixture.m_controller->setProjectBoundary(QStringLiteral("demo"), boundary, std::nullopt, &error),
		qPrintable(error)
	);
	QCOMPARE(area->text(), QStringLiteral("Change capture area…"));
	QVERIFY(summary->property("fullText").toString().contains(QStringLiteral("1920 × 1080 px")));
	QVERIFY(summary->property("fullText").toString().contains(QStringLiteral("Full window")));
	QVERIFY(summary->toolTip().contains(QStringLiteral("Source-pixel bounds")));
	QVERIFY(summary->toolTip().contains(QStringLiteral("scale")));
	QVERIFY(summary->accessibleName().contains(QStringLiteral("Firefox")));
	QVERIFY(clear->isEnabled());

	QSignalSpy requested(&window, &MainWindow::captureAreaRequested);
	area->click();
	QCOMPARE(requested.count(), 1);
	QCOMPARE(requested.at(0).at(0).toString(), QStringLiteral("demo"));

	window.setCaptureAreaConfigurationActive(true, QStringLiteral("demo"));
	QVERIFY(!area->isEnabled());
	QVERIFY(!clear->isEnabled());
	QVERIFY(summary->property("fullText").toString().contains(QStringLiteral("Selecting")));
	window.setCaptureAreaConfigurationActive(false, QStringLiteral("demo"));
	QVERIFY(area->isEnabled());
	QVERIFY(clear->isEnabled());

	clear->click();
	QVERIFY(!fixture.m_projects.boundary(QStringLiteral("demo")).has_value());
	QCOMPARE(area->text(), QStringLiteral("Set capture area…"));
	QVERIFY(!clear->isEnabled());

	QVERIFY(fixture.m_controller->setProjectBoundary(
		QStringLiteral("demo"), boundary, std::nullopt, &error
	));
	window.setCapabilities(false, false, false, false);
	QVERIFY(!area->isEnabled());
	QVERIFY(clear->isEnabled());
	window.setCapabilities(true, true, true, true);

	fixture.m_projects.setAtomicWriter(
		[](const QString&, const QByteArray&, QString* writerError)
		{
			if (writerError)
			{
				*writerError = QStringLiteral("Simulated write failure");
			}
			return false;
		}
	);
	deck::CaptureBoundaryConfig retryBoundary = boundary;
	retryBoundary.m_sourceHint = QStringLiteral("Retry Window");
	window.showCaptureAreaRetry(
		QStringLiteral("demo"),
		retryBoundary,
		false,
		fixture.m_controller->projectBoundaryGeneration(QStringLiteral("demo")),
		QStringLiteral("Simulated write failure")
	);
	QVERIFY(!retry->isHidden());
	retry->click();
	QVERIFY(!retry->isHidden());
	QCOMPARE(
		fixture.m_projects.boundary(QStringLiteral("demo"))->m_sourceHint,
		boundary.m_sourceHint
	);
	fixture.m_projects.setAtomicWriter({});
	retry->click();
	QVERIFY(retry->isHidden());
	QCOMPARE(
		fixture.m_projects.boundary(QStringLiteral("demo"))->m_sourceHint,
		QStringLiteral("Retry Window")
	);
}

void ProjectTest::directEditAndManagePreselectProject()
{
	ProjectFixture fixture;
	deck::ProjectConfig first;
	first.m_id = QStringLiteral("ssrd");
	first.m_label = QStringLiteral("SSRD");
	QVERIFY(fixture.m_controller->createProject(first).m_accepted);
	deck::ProjectConfig second;
	second.m_id = QStringLiteral("ssrd-two");
	second.m_label = QStringLiteral("SSRD");
	QVERIFY(fixture.m_controller->createProject(second).m_accepted);

	ProjectManagerDialog manager(&fixture.m_projects, fixture.m_controller.get(), QStringLiteral("ssrd-two"));
	auto* list = manager.findChild<QListWidget*>(QStringLiteral("projectList"));
	QVERIFY(list);
	QVERIFY(list->currentItem());
	QCOMPARE(list->currentItem()->data(Qt::UserRole).toString(), QStringLiteral("ssrd-two"));
	QCOMPARE(list->item(0)->text(), QStringLiteral("SSRD (ssrd)"));
	QCOMPARE(list->item(1)->text(), QStringLiteral("SSRD (ssrd-two)"));

	deck::ProjectConfig renamed = second;
	renamed.m_label = QStringLiteral("SSRD edited");
	QVERIFY(fixture.m_controller->updateProject(renamed).m_accepted);
	QVERIFY(list->currentItem());
	QCOMPARE(list->currentItem()->data(Qt::UserRole).toString(), QStringLiteral("ssrd-two"));
	QCOMPARE(list->item(1)->text(), QStringLiteral("SSRD edited"));

	ProjectEditorDialog cancelDialog(
		&fixture.m_projects, fixture.m_controller.get(), QStringLiteral("ssrd")
	);
	auto* cancelLabel = cancelDialog.findChild<QLineEdit*>(QStringLiteral("projectLabel"));
	QVERIFY(cancelLabel);
	QCOMPARE(cancelLabel->text(), QStringLiteral("SSRD"));
	cancelLabel->setText(QStringLiteral("Should not save"));
	cancelDialog.reject();
	QCOMPARE(
		fixture.m_projects.project(QStringLiteral("ssrd"))->m_label, QStringLiteral("SSRD")
	);

	MainWindow window(&fixture.m_projects, fixture.m_controller.get());
	auto* combo = window.findChild<QComboBox*>(QStringLiteral("projectSelector"));
	auto* edit = window.findChild<QPushButton*>(QStringLiteral("editProject"));
	QVERIFY(combo && edit);
	const int targetIndex = combo->findData(QStringLiteral("ssrd-two"));
	QVERIFY(targetIndex >= 0);
	combo->setCurrentIndex(targetIndex);
	QString editedId;
	QTimer::singleShot(
		0,
		[&editedId]()
		{
			auto* dialog =
				qobject_cast<ProjectEditorDialog*>(QApplication::activeModalWidget());
			if (!dialog)
			{
				return;
			}
			auto* id = dialog->findChild<QLineEdit*>(QStringLiteral("projectId"));
			auto* label = dialog->findChild<QLineEdit*>(QStringLiteral("projectLabel"));
			auto* save = dialog->findChild<QPushButton*>(QStringLiteral("saveProject"));
			if (!id || !label || !save)
			{
				dialog->reject();
				return;
			}
			editedId = id->text();
			label->setText(QStringLiteral("SSRD saved"));
			save->click();
		}
	);
	edit->click();
	QCOMPARE(editedId, QStringLiteral("ssrd-two"));
	QCOMPARE(
		fixture.m_projects.project(QStringLiteral("ssrd-two"))->m_label,
		QStringLiteral("SSRD saved")
	);
	QCOMPARE(
		fixture.m_projects.project(QStringLiteral("ssrd-two"))->m_id, QStringLiteral("ssrd-two")
	);
	QCOMPARE(combo->currentData().toString(), QStringLiteral("ssrd-two"));
	QVERIFY(combo->currentText().contains(QStringLiteral("SSRD saved")));
}

void ProjectTest::mainWindowRetrySaveAppearsAfterFailure()
{
	ProjectFixture fixture;
	MainWindow window(&fixture.m_projects, fixture.m_controller.get());
	auto* retry = window.findChild<QPushButton*>(QStringLiteral("retrySave"));
	QVERIFY(retry);
	QVERIFY(retry->isHidden());
	deck::ProjectConfig project;
	project.m_id = QStringLiteral("demo");
	project.m_label = QStringLiteral("Demo");
	QVERIFY(fixture.m_controller->createProject(project).m_accepted);
	deck::Command start;
	start.m_requestId = QStringLiteral("start-for-retry");
	start.m_type = deck::CommandType::StartSession;
	start.m_project = QStringLiteral("demo");
	QVERIFY(fixture.m_controller->execute(start).m_accepted);
	fixture.m_store.setAtomicWriter(
		[](const QString&, const QByteArray&, QString* writerError)
		{
			if (writerError)
			{
				*writerError = QStringLiteral("Simulated disk full");
			}
			return false;
		}
	);
	deck::Command end;
	end.m_requestId = QStringLiteral("end-for-retry");
	end.m_type = deck::CommandType::EndSession;
	QVERIFY(!fixture.m_controller->execute(end).m_accepted);
	QVERIFY(!retry->isHidden());
	fixture.m_store.setAtomicWriter({});
	retry->click();
	QVERIFY(retry->isHidden());
	const auto sessions = fixture.m_store.sessions();
	QCOMPARE(sessions.size(), 1);
	QCOMPARE(sessions.first().m_status, deck::SessionStatus::Complete);
}

void ProjectTest::speechSettingsPanelReachesReadyWithFakeWorker()
{
	QString python = QStandardPaths::findExecutable(QStringLiteral("python"));
	if (python.isEmpty())
	{
		python = QStandardPaths::findExecutable(QStringLiteral("python3"));
	}
	if (python.isEmpty())
	{
		QSKIP("Python is not installed");
	}
	const bool hadPython = qEnvironmentVariableIsSet("PLAYTEST_WORKER_PYTHON");
	const QByteArray previousPython = qgetenv("PLAYTEST_WORKER_PYTHON");
	const bool hadWorker = qEnvironmentVariableIsSet("PLAYTEST_WORKER");
	const QByteArray previousWorker = qgetenv("PLAYTEST_WORKER");
	const bool hadFixture = qEnvironmentVariableIsSet("PLAYTEST_SPEECH_FIXTURE");
	const QByteArray previousFixture = qgetenv("PLAYTEST_SPEECH_FIXTURE");
	qputenv("PLAYTEST_WORKER_PYTHON", python.toUtf8());
	qputenv("PLAYTEST_WORKER", QByteArrayLiteral(DECK_FAKEWORKER_PATH));

	ProjectFixture fixture;
	QTemporaryDir modelRoot;
	QVERIFY(modelRoot.isValid());
	const QDir root(modelRoot.path());
	const QByteArray modelBytes = QByteArrayLiteral("tiny weights");
	const QByteArray configBytes = QByteArrayLiteral("{\"config\":true}");
	const QString sourceDir = root.filePath(QStringLiteral("model source"));
	QDir().mkpath(sourceDir);
	{
		QFile model(sourceDir + QStringLiteral("/model.bin"));
		QVERIFY(model.open(QIODevice::WriteOnly));
		model.write(modelBytes);
		QFile config(sourceDir + QStringLiteral("/config.json"));
		QVERIFY(config.open(QIODevice::WriteOnly));
		config.write(configBytes);
	}
	const QString cacheRoot = root.filePath(QStringLiteral("model cache"));
	QDir().mkpath(cacheRoot + QStringLiteral("/small-rev-1"));
	QVERIFY(QFile::copy(
		sourceDir + QStringLiteral("/model.bin"),
		cacheRoot + QStringLiteral("/small-rev-1/model.bin")
	));
	QVERIFY(QFile::copy(
		sourceDir + QStringLiteral("/config.json"),
		cacheRoot + QStringLiteral("/small-rev-1/config.json")
	));
	const auto sha = [](const QByteArray& bytes)
	{
		return QString::fromLatin1(
			QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex()
		);
	};
	QJsonObject firstFile;
	firstFile.insert(QStringLiteral("path"), QStringLiteral("model.bin"));
	firstFile.insert(
		QStringLiteral("url"),
		QUrl::fromLocalFile(sourceDir + QStringLiteral("/model.bin")).toString()
	);
	firstFile.insert(QStringLiteral("size"), modelBytes.size());
	firstFile.insert(QStringLiteral("sha256"), sha(modelBytes));
	QJsonObject secondFile;
	secondFile.insert(QStringLiteral("path"), QStringLiteral("config.json"));
	secondFile.insert(
		QStringLiteral("url"),
		QUrl::fromLocalFile(sourceDir + QStringLiteral("/config.json")).toString()
	);
	secondFile.insert(QStringLiteral("size"), configBytes.size());
	secondFile.insert(QStringLiteral("sha256"), sha(configBytes));
	QJsonObject model;
	model.insert(QStringLiteral("id"), QStringLiteral("small"));
	model.insert(QStringLiteral("displayName"), QStringLiteral("Tiny model"));
	model.insert(QStringLiteral("revision"), QStringLiteral("rev-1"));
	model.insert(QStringLiteral("files"), QJsonArray{firstFile, secondFile});
	QJsonObject manifest;
	manifest.insert(QStringLiteral("format"), QStringLiteral("playtest-deck-model-manifest"));
	manifest.insert(QStringLiteral("version"), 1);
	manifest.insert(QStringLiteral("models"), QJsonArray{model});
	const QString manifestPath = root.filePath(QStringLiteral("manifest.json"));
	QFile manifestFile(manifestPath);
	QVERIFY(manifestFile.open(QIODevice::WriteOnly));
	manifestFile.write(QJsonDocument(manifest).toJson());
	manifestFile.close();
	const QString fixturePath = root.filePath(QStringLiteral("fixture.wav"));
	QFile fixtureFile(fixturePath);
	QVERIFY(fixtureFile.open(QIODevice::WriteOnly));
	fixtureFile.write("wav");
	fixtureFile.close();
	qputenv("PLAYTEST_SPEECH_FIXTURE", fixturePath.toUtf8());

	deck::SpeechModelManager models(cacheRoot, manifestPath);
	deck::SpeechSetupController setup(&fixture.m_projects, &models);
	setup.setApplicationDirectory(root.filePath(QStringLiteral("app/bin")));
	setup.setWorkingDirectory(root.filePath(QStringLiteral("work")));
	setup.setExpectedPhrase(QStringLiteral("fake spoken phrase"));
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::ModelPresent);

	SpeechSettingsWidget widget(&setup, &fixture.m_projects);
	auto* state = widget.findChild<QLabel*>(QStringLiteral("speechStateLabel"));
	auto* primary = widget.findChild<QPushButton*>(QStringLiteral("speechInstallButton"));
	auto* copy = widget.findChild<QPushButton*>(QStringLiteral("speechCopyDetails"));
	QVERIFY(state && primary && copy);
	QVERIFY(state->text().contains(QStringLiteral("Model present")));
	QCOMPARE(primary->text(), QStringLiteral("Verify offline"));
	QSignalSpy probeSpy(&setup, &deck::SpeechSetupController::probeFinished);
	primary->click();
	QTRY_COMPARE_WITH_TIMEOUT(probeSpy.count(), 1, 10000);
	QVERIFY(probeSpy.at(0).at(0).toBool());
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::Ready);
	QVERIFY(state->text().contains(QStringLiteral("Ready")));
	QCOMPARE(primary->text(), QStringLiteral("Test dictation"));
	copy->click();
	QVERIFY(QGuiApplication::clipboard()->text().contains(QStringLiteral("State: ready")));

	const QString cachedModelPath = cacheRoot + QStringLiteral("/small-rev-1/model.bin");
	QFile damage(cachedModelPath);
	QVERIFY(damage.open(QIODevice::WriteOnly));
	damage.write("damaged");
	damage.close();
	setup.refresh();
	QCOMPARE(setup.state(), deck::SpeechSetupController::State::Failed);
	QCOMPARE(primary->text(), QStringLiteral("Restore installation"));

	if (hadPython)
	{
		qputenv("PLAYTEST_WORKER_PYTHON", previousPython);
	}
	else
	{
		qunsetenv("PLAYTEST_WORKER_PYTHON");
	}
	if (hadWorker)
	{
		qputenv("PLAYTEST_WORKER", previousWorker);
	}
	else
	{
		qunsetenv("PLAYTEST_WORKER");
	}
	if (hadFixture)
	{
		qputenv("PLAYTEST_SPEECH_FIXTURE", previousFixture);
	}
	else
	{
		qunsetenv("PLAYTEST_SPEECH_FIXTURE");
	}
}

QTEST_MAIN(ProjectTest)
