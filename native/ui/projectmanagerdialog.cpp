#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStringList>
#include <QVBoxLayout>

#include "../core/sessioncontroller.hpp"
#include "../storage/sessionstore.hpp"
#include "projecteditordialog.hpp"
#include "projectmanagerdialog.hpp"

ProjectManagerDialog::ProjectManagerDialog(
	deck::ProjectStore* projects,
	deck::SessionController* controller,
	const QString& initialProjectId,
	QWidget* parent
)
	: QDialog(parent), m_projects(projects), m_controller(controller),
	  m_initialProjectId(initialProjectId)
{
	setWindowTitle(QStringLiteral("Manage projects"));
	resize(560, 420);
	auto* layout = new QVBoxLayout(this);
	layout->addWidget(new QLabel(QStringLiteral("Configured projects")));
	m_list = new QListWidget;
	m_list->setObjectName(QStringLiteral("projectList"));
	layout->addWidget(m_list, 1);
	auto* buttons = new QHBoxLayout;
	auto* create = new QPushButton(QStringLiteral("New project…"));
	create->setObjectName(QStringLiteral("newProject"));
	m_edit = new QPushButton(QStringLiteral("Edit…"));
	m_edit->setObjectName(QStringLiteral("editProject"));
	m_delete = new QPushButton(QStringLiteral("Delete…"));
	m_delete->setObjectName(QStringLiteral("deleteProject"));
	auto* import = new QPushButton(QStringLiteral("Import existing configuration…"));
	import->setObjectName(QStringLiteral("importProjectConfig"));
	auto* close = new QPushButton(QStringLiteral("Close"));
	buttons->addWidget(create);
	buttons->addWidget(m_edit);
	buttons->addWidget(m_delete);
	buttons->addWidget(import);
	buttons->addStretch(1);
	buttons->addWidget(close);
	layout->addLayout(buttons);
	connect(create, &QPushButton::clicked, this, &ProjectManagerDialog::createProject);
	connect(m_edit, &QPushButton::clicked, this, &ProjectManagerDialog::editProject);
	connect(m_delete, &QPushButton::clicked, this, &ProjectManagerDialog::deleteProject);
	connect(import, &QPushButton::clicked, this, &ProjectManagerDialog::importConfiguration);
	connect(close, &QPushButton::clicked, this, &QDialog::accept);
	connect(
		m_list,
		&QListWidget::itemSelectionChanged,
		this,
		[this]()
		{
			updateSelectionState();
		}
	);
	connect(
		m_controller, &deck::SessionController::projectsChanged, this, &ProjectManagerDialog::reload
	);
	connect(
		m_controller,
		&deck::SessionController::activeSessionChanged,
		this,
		&ProjectManagerDialog::reload
	);
	reload();
}

void ProjectManagerDialog::reload()
{
	const QString previous = selectedProjectId();
	const QString preferred = previous.isEmpty() ? m_initialProjectId : previous;
	m_initialProjectId.clear();
	m_list->clear();
	QMap<QString, int> labelCounts;
	for (const auto& project : m_projects->projects())
	{
		labelCounts[project.m_label] += 1;
	}
	QListWidgetItem* preferredItem = nullptr;
	for (const auto& project : m_projects->projects())
	{
		const QString label = labelCounts.value(project.m_label) > 1
			? project.m_label + QStringLiteral(" (") + project.m_id + QStringLiteral(")")
			: project.m_label;
		auto* item = new QListWidgetItem(label, m_list);
		item->setData(Qt::UserRole, project.m_id);
		if (project.m_id == preferred)
		{
			preferredItem = item;
		}
	}
	if (preferredItem)
	{
		m_list->setCurrentItem(preferredItem);
	}
	else if (m_list->currentItem() == nullptr && m_list->count() > 0)
	{
		m_list->setCurrentRow(0);
	}
	updateSelectionState();
}

void ProjectManagerDialog::updateSelectionState()
{
	const QString id = selectedProjectId();
	const bool selected = !id.isEmpty();
	m_edit->setEnabled(selected);
	m_delete->setEnabled(selected);
	if (!selected)
	{
		m_delete->setToolTip(QString());
		return;
	}
	const deck::ProjectConflict conflict =
		m_controller->projectConflict(id, deck::ProjectAction::RemoveProject);
	m_delete->setToolTip(conflict.m_blocked ? conflict.m_reason : QString());
}

QString ProjectManagerDialog::selectedProjectId() const
{
	const auto* item = m_list->currentItem();
	return item ? item->data(Qt::UserRole).toString() : QString();
}

void ProjectManagerDialog::createProject()
{
	if (runProjectEditor(m_projects, m_controller, QString(), this))
	{
		reload();
	}
}

void ProjectManagerDialog::editProject()
{
	const QString id = selectedProjectId();
	if (id.isEmpty())
	{
		return;
	}
	if (runProjectEditor(m_projects, m_controller, id, this))
	{
		reload();
	}
}

void ProjectManagerDialog::deleteProject()
{
	const QString id = selectedProjectId();
	const auto project = m_projects->project(id);
	if (id.isEmpty() || !project)
	{
		return;
	}
	const deck::ProjectConflict conflict =
		m_controller->projectConflict(id, deck::ProjectAction::RemoveProject);
	if (conflict.m_blocked)
	{
		QString details = conflict.m_reason;
		QStringList lines;
		if (!conflict.m_sessionId.isEmpty())
		{
			lines.append(QStringLiteral("Session: ") + conflict.m_sessionId);
		}
		if (!conflict.m_jobKind.isEmpty())
		{
			lines.append(QStringLiteral("Job kind: ") + conflict.m_jobKind);
		}
		if (!conflict.m_jobStatus.isEmpty())
		{
			lines.append(QStringLiteral("Job status: ") + conflict.m_jobStatus);
		}
		QMessageBox::warning(
			this,
			QStringLiteral("Delete project"),
			lines.isEmpty()
				? details
				: details + QStringLiteral("\n\n") + lines.join(QLatin1Char('\n'))
		);
		return;
	}
	int retainedSessions = 0;
	const auto sessions = m_controller->store()->sessions();
	for (auto it = sessions.constBegin(); it != sessions.constEnd(); ++it)
	{
		if (it.value().m_project == id)
		{
			++retainedSessions;
		}
	}
	const QString location = QDir(m_projects->outputDirectory()).absoluteFilePath(id);
	QMessageBox confirm(this);
	confirm.setIcon(QMessageBox::Warning);
	confirm.setWindowTitle(QStringLiteral("Delete project"));
	confirm.setText(QStringLiteral("Delete project “%1”?").arg(project->m_label));
	confirm.setInformativeText(
		QStringLiteral("Project ID: %1\nLocation: %2\nRetained sessions: %3\n\n"
					   "Your recordings and reports will stay on disk.")
			.arg(id, QDir::toNativeSeparators(location))
			.arg(retainedSessions)
	);
	confirm.setStandardButtons(QMessageBox::Cancel | QMessageBox::Yes);
	confirm.setDefaultButton(QMessageBox::Cancel);
	if (confirm.exec() != QMessageBox::Yes)
	{
		return;
	}
	const deck::CommandResult result = m_controller->removeProject(id);
	if (!result.m_accepted)
	{
		QMessageBox::warning(
			this,
			QStringLiteral("Delete project"),
			result.m_error.isEmpty() ? QStringLiteral("Could not remove project") : result.m_error
		);
		return;
	}
	QSettings settings;
	settings.remove(QStringLiteral("editEveryScreenshot/") + id);
	reload();
}

void ProjectManagerDialog::importConfiguration()
{
	const QString file = QFileDialog::getOpenFileName(
		this,
		QStringLiteral("Import existing configuration"),
		QDir::currentPath(),
		QStringLiteral("Playtest Deck configuration (*.json);;All files (*)")
	);
	if (file.isEmpty())
	{
		return;
	}
	const deck::CommandResult result = m_controller->importLegacyConfiguration(file);
	if (!result.m_accepted)
	{
		QMessageBox::warning(
			this,
			QStringLiteral("Import configuration"),
			result.m_error.isEmpty() ? QStringLiteral("Could not import configuration")
									 : result.m_error
		);
		return;
	}
	reload();
}
