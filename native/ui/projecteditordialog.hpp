#pragma once

#include <QDialog>
#include <QString>

#include "../storage/projectstore.hpp"

class QCheckBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;

namespace deck
{
	class SessionController;
}

class ProjectEditorDialog : public QDialog
{
	Q_OBJECT
public:
	ProjectEditorDialog(
		deck::ProjectStore* projects,
		deck::SessionController* controller,
		const QString& projectId,
		QWidget* parent = nullptr
	);

	bool commit(QString* error = nullptr);

private:
	bool creating() const;
	void onLabelChanged();
	void onIdChanged();
	void onRepoChanged();
	void updateBoundarySummary();
	void setError(const QString& message);
	QString suggestedAvailableId() const;

	deck::ProjectStore* m_projects;
	deck::SessionController* m_controller;
	QString m_originalId;
	QLineEdit* m_idEdit;
	QLineEdit* m_labelEdit;
	QLineEdit* m_repoEdit;
	QPlainTextEdit* m_promptEdit;
	QCheckBox* m_editEveryCheck;
	QLabel* m_sessionLocation;
	QLabel* m_boundarySummary;
	QLabel* m_warning;
	QLabel* m_error;
	QPushButton* m_useSuggestion;
	QPushButton* m_saveButton;
	bool m_idEditedByUser = false;
};

bool runProjectEditor(
	deck::ProjectStore* projects,
	deck::SessionController* controller,
	const QString& projectId,
	QWidget* parent = nullptr
);
