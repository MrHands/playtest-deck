#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

#include "../core/sessioncontroller.hpp"
#include "projecteditordialog.hpp"

ProjectEditorDialog::ProjectEditorDialog(
	deck::ProjectStore* projects,
	deck::SessionController* controller,
	const QString& projectId,
	QWidget* parent
)
	: QDialog(parent), m_projects(projects), m_controller(controller), m_originalId(projectId)
{
	setWindowTitle(creating() ? QStringLiteral("Create project") : QStringLiteral("Edit project"));
	resize(560, 520);
	auto* layout = new QVBoxLayout(this);
	auto* form = new QFormLayout;
	m_idEdit = new QLineEdit;
	m_idEdit->setObjectName(QStringLiteral("projectId"));
	m_idEdit->setReadOnly(!creating());
	m_idEdit->setPlaceholderText(QStringLiteral("lowercase-slug"));
	form->addRow(QStringLiteral("Project ID"), m_idEdit);
	m_labelEdit = new QLineEdit;
	m_labelEdit->setObjectName(QStringLiteral("projectLabel"));
	form->addRow(QStringLiteral("Display name"), m_labelEdit);
	auto* repoRow = new QHBoxLayout;
	m_repoEdit = new QLineEdit;
	m_repoEdit->setObjectName(QStringLiteral("projectRepo"));
	m_repoEdit->setPlaceholderText(QStringLiteral("Optional Git repository folder"));
	repoRow->addWidget(m_repoEdit, 1);
	auto* browse = new QPushButton(QStringLiteral("Browse…"));
	browse->setObjectName(QStringLiteral("browseProjectRepo"));
	repoRow->addWidget(browse);
	form->addRow(QStringLiteral("Git folder"), repoRow);
	m_warning = new QLabel;
	m_warning->setObjectName(QStringLiteral("projectWarning"));
	m_warning->setWordWrap(true);
	m_warning->setStyleSheet(QStringLiteral("color: #ffc174;"));
	form->addRow(QString(), m_warning);
	m_promptEdit = new QPlainTextEdit;
	m_promptEdit->setObjectName(QStringLiteral("projectPrompt"));
	m_promptEdit->setMaximumHeight(90);
	m_promptEdit->setPlaceholderText(
		QStringLiteral("Optional transcription vocabulary prompt for this project")
	);
	form->addRow(QStringLiteral("Vocabulary prompt"), m_promptEdit);
	m_sessionLocation = new QLabel;
	m_sessionLocation->setObjectName(QStringLiteral("sessionLocation"));
	m_sessionLocation->setWordWrap(true);
	m_sessionLocation->setTextInteractionFlags(Qt::TextSelectableByMouse);
	form->addRow(QStringLiteral("Session location"), m_sessionLocation);
	m_boundarySummary = new QLabel;
	m_boundarySummary->setObjectName(QStringLiteral("boundarySummary"));
	m_boundarySummary->setWordWrap(true);
	form->addRow(QStringLiteral("Capture area"), m_boundarySummary);
	m_editEveryCheck = new QCheckBox(QStringLiteral("Edit every screenshot after capture"));
	m_editEveryCheck->setObjectName(QStringLiteral("editEveryScreenshot"));
	form->addRow(QString(), m_editEveryCheck);
	layout->addLayout(form);
	m_error = new QLabel;
	m_error->setObjectName(QStringLiteral("projectError"));
	m_error->setWordWrap(true);
	m_error->setTextInteractionFlags(Qt::TextSelectableByMouse);
	layout->addWidget(m_error);
	m_useSuggestion = new QPushButton;
	m_useSuggestion->setObjectName(QStringLiteral("useProjectIdSuggestion"));
	m_useSuggestion->setVisible(false);
	layout->addWidget(m_useSuggestion, 0, Qt::AlignLeft);
	auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
	m_saveButton = buttons->button(QDialogButtonBox::Save);
	m_saveButton->setObjectName(QStringLiteral("saveProject"));
	layout->addWidget(buttons);

	if (const auto existing = m_projects->project(projectId))
	{
		m_labelEdit->setText(existing->m_label);
		m_idEdit->setText(existing->m_id);
		m_repoEdit->setText(existing->m_repo);
		m_promptEdit->setPlainText(existing->m_prompt);
	}
	QSettings settings;
	m_editEveryCheck->setChecked(
		settings.value(QStringLiteral("editEveryScreenshot/") + projectId, false).toBool()
	);
	updateBoundarySummary();
	onIdChanged();
	onRepoChanged();

	connect(
		m_labelEdit,
		&QLineEdit::textChanged,
		this,
		[this]()
		{
			onLabelChanged();
		}
	);
	connect(
		m_idEdit,
		&QLineEdit::textEdited,
		this,
		[this](const QString&)
		{
			m_idEditedByUser = true;
			onIdChanged();
		}
	);
	connect(
		m_idEdit,
		&QLineEdit::textChanged,
		this,
		[this]()
		{
			onIdChanged();
		}
	);
	connect(
		m_repoEdit,
		&QLineEdit::textChanged,
		this,
		[this]()
		{
			onRepoChanged();
		}
	);
	connect(
		browse,
		&QPushButton::clicked,
		this,
		[this]()
		{
			const QString start =
				m_repoEdit->text().isEmpty() ? QDir::homePath() : m_repoEdit->text();
			const QString selected = QFileDialog::getExistingDirectory(
				this, QStringLiteral("Choose Git repository folder"), start
			);
			if (!selected.isEmpty())
			{
				m_repoEdit->setText(QDir::toNativeSeparators(selected));
			}
		}
	);
	connect(
		m_useSuggestion,
		&QPushButton::clicked,
		this,
		[this]()
		{
			const QString suggestion = suggestedAvailableId();
			if (!suggestion.isEmpty())
			{
				m_idEdit->setText(suggestion);
				m_idEditedByUser = true;
				m_error->clear();
				m_useSuggestion->setVisible(false);
			}
		}
	);
	connect(
		buttons,
		&QDialogButtonBox::accepted,
		this,
		[this]()
		{
			commit();
		}
	);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

bool ProjectEditorDialog::creating() const
{
	return m_originalId.isEmpty();
}

void ProjectEditorDialog::onLabelChanged()
{
	if (creating() && !m_idEditedByUser)
	{
		m_idEdit->setText(deck::ProjectStore::suggestId(m_labelEdit->text()));
	}
}

void ProjectEditorDialog::onIdChanged()
{
	QString id = m_idEdit->text().trimmed();
	if (id.isEmpty())
	{
		id = QStringLiteral("<project-id>");
	}
	m_sessionLocation->setText(
		QDir(m_projects->outputDirectory()).absoluteFilePath(id + QStringLiteral("/")) +
		QStringLiteral("\nThe session directory is fixed; renaming the project never moves files.")
	);
}

void ProjectEditorDialog::onRepoChanged()
{
	const QString repo = m_repoEdit->text().trimmed();
	if (repo.isEmpty())
	{
		m_warning->clear();
		return;
	}
	const QFileInfo info(repo);
	if (!info.exists() || !info.isDir())
	{
		m_warning->setText(QStringLiteral(
			"Repository folder was not found. You can continue; Git metadata will be unavailable."
		));
		return;
	}
	m_warning->clear();
}

void ProjectEditorDialog::updateBoundarySummary()
{
	const auto boundary = m_projects->boundary(m_originalId);
	const bool hasBoundary = boundary.has_value() && boundary->isValid();
	if (!hasBoundary)
	{
		m_boundarySummary->setText(QStringLiteral(
			"No saved capture area. Choose one in the deck with Set capture area before your "
			"first screenshot."
		));
		return;
	}
	QString rectangle;
	if (boundary->m_fullWindow)
	{
		rectangle = QStringLiteral("Full window");
	}
	else
	{
		rectangle = QStringLiteral("%1,%2 %3×%4")
						.arg(boundary->m_rectangle.x())
						.arg(boundary->m_rectangle.y())
						.arg(boundary->m_rectangle.width())
						.arg(boundary->m_rectangle.height());
	}
	m_boundarySummary->setText(QStringLiteral("%1 · %2\n%3 · %4×%5 source pixels · scale %6\n"
											  "Change or clear this area in the deck with Set "
											  "capture area or Clear area.")
								   .arg(
									   boundary->m_sourceKind,
									   boundary->m_sourceHint,
									   rectangle,
									   QString::number(boundary->m_pixelWidth),
									   QString::number(boundary->m_pixelHeight),
									   QString::number(boundary->m_scale)
								   ));
}

void ProjectEditorDialog::setError(const QString& message)
{
	m_error->setStyleSheet(QStringLiteral(
		"color: #ffffff; background-color: #7a1c14; border-radius: 4px; padding: 6px; "
		"font-weight: 600;"
	));
	m_error->setText(QStringLiteral("⚠ ") + message);
}

QString ProjectEditorDialog::suggestedAvailableId() const
{
	QString base = m_idEdit->text().trimmed();
	if (!deck::ProjectStore::validId(base))
	{
		base = deck::ProjectStore::suggestId(m_labelEdit->text());
	}
	if (base.isEmpty())
	{
		base = QStringLiteral("project");
	}
	const auto taken = [this](const QString& id)
	{
		return m_projects->project(id).has_value() ||
			m_projects->retiredProjectIds().contains(id) ||
			m_projects->ownedProjectIds().contains(id) || deck::ProjectStore::isReservedId(id);
	};
	if (creating() && !taken(base))
	{
		return base;
	}
	for (int suffix = 2; suffix < 1000; ++suffix)
	{
		const QString tail = QStringLiteral("-") + QString::number(suffix);
		const QString candidate = base.left(63 - tail.size()) + tail;
		if (deck::ProjectStore::validId(candidate) && !taken(candidate))
		{
			return candidate;
		}
	}
	return QString();
}

bool ProjectEditorDialog::commit(QString* error)
{
	const QString id = m_idEdit->text().trimmed();
	deck::ProjectConfig project;
	project.m_id = id;
	project.m_label = m_labelEdit->text().trimmed();
	project.m_repo = m_repoEdit->text().trimmed();
	project.m_prompt = m_promptEdit->toPlainText().trimmed();
	QString message;
	QSettings settings;
	const bool editPreference = m_editEveryCheck->isChecked();
	if (!creating())
	{
		const auto existing = m_projects->project(m_originalId);
		if (!existing)
		{
			message = QStringLiteral("Project no longer exists");
			setError(message);
			if (error)
			{
				*error = message;
			}
			return false;
		}
		const bool metadataChanged = existing->m_label != project.m_label ||
			existing->m_repo != project.m_repo || existing->m_prompt != project.m_prompt ||
			existing->m_id != id;
		const bool preferenceChanged =
			settings.value(QStringLiteral("editEveryScreenshot/") + m_originalId, false).toBool() !=
			editPreference;
		if (!metadataChanged && !preferenceChanged)
		{
			m_error->clear();
			accept();
			return true;
		}
		const deck::ProjectConflict conflict =
			m_controller->projectConflict(id, deck::ProjectAction::EditMetadata);
		if (conflict.m_blocked)
		{
			setError(conflict.m_reason);
			if (error)
			{
				*error = conflict.m_reason;
			}
			return false;
		}
		if (metadataChanged)
		{
			const deck::CommandResult result = m_controller->updateProject(project);
			if (!result.m_accepted)
			{
				message = result.m_error.isEmpty() ? QStringLiteral("Could not save project")
												   : result.m_error;
				setError(message);
				if (error)
				{
					*error = message;
				}
				return false;
			}
		}
		settings.setValue(
			QStringLiteral("editEveryScreenshot/") + m_originalId, editPreference
		);
		m_error->clear();
		accept();
		return true;
	}

	const deck::CommandResult result = m_controller->createProject(project);
	if (!result.m_accepted)
	{
		message =
			result.m_error.isEmpty() ? QStringLiteral("Could not save project") : result.m_error;
		const QString suggestion = suggestedAvailableId();
		if (!suggestion.isEmpty() && suggestion != id &&
			(message.contains(QStringLiteral("exists")) ||
			 message.contains(QStringLiteral("retired")) ||
			 message.contains(QStringLiteral("owned")) ||
			 message.contains(QStringLiteral("reserved"))))
		{
			message += QStringLiteral("\nSuggested ID: ") + suggestion;
			m_useSuggestion->setText(QStringLiteral("Use suggested ID: ") + suggestion);
			m_useSuggestion->setVisible(true);
		}
		setError(message);
		if (error)
		{
			*error = message;
		}
		return false;
	}
	settings.setValue(QStringLiteral("editEveryScreenshot/") + id, editPreference);
	m_error->clear();
	accept();
	return true;
}

bool runProjectEditor(
	deck::ProjectStore* projects,
	deck::SessionController* controller,
	const QString& projectId,
	QWidget* parent
)
{
	ProjectEditorDialog dialog(projects, controller, projectId, parent);
	return dialog.exec() == QDialog::Accepted;
}
