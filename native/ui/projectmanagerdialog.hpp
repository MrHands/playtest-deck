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
		deck::ProjectStore* projects, deck::SessionController* controller, QWidget* parent = nullptr
	);

	void reload();

private:
	void createProject();
	void editProject();
	void deleteProject();
	void importConfiguration();
	QString selectedProjectId() const;

	deck::ProjectStore* m_projects;
	deck::SessionController* m_controller;
	QListWidget* m_list;
	QPushButton* m_edit;
	QPushButton* m_delete;
};
