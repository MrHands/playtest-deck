#pragma once

#include <QDialog>
#include <QString>

#include "../storage/projectstore.hpp"

class QListWidget;
class QPushButton;

namespace deck
{
	class SessionController;
}

class ProjectManagerDialog : public QDialog
{
	Q_OBJECT
public:
	ProjectManagerDialog(
		deck::ProjectStore* projects,
		deck::SessionController* controller,
		const QString& initialProjectId = QString(),
		QWidget* parent = nullptr
	);

	void reload();

private:
	void createProject();
	void editProject();
	void deleteProject();
	void importConfiguration();
	QString selectedProjectId() const;
	void updateSelectionState();

	deck::ProjectStore* m_projects;
	deck::SessionController* m_controller;
	QString m_initialProjectId;
	QListWidget* m_list;
	QPushButton* m_edit;
	QPushButton* m_delete;
};
