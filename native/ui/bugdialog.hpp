#pragma once

#include <QDialog>
#include <QString>

#include "sessioncontroller.hpp"

class DrawingCanvas;
class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QToolButton;

class BugDialog : public QDialog
{
	Q_OBJECT
public:
	BugDialog(
		deck::SessionController* controller,
		const QString& sessionKey,
		const QString& draftId,
		QWidget* parent = nullptr
	);

	QString draftId() const;

public slots:
	void refreshFromState();

private slots:
	void onDictate();
	void onRetryCapture();
	void onSaveBug();
	void onSaveDraft();
	void onDiscard();
	void onRetryTake();
	void onReviewTake();

private:
	const deck::BugDraft* currentDraft() const;
	void updateStrokes();
	void updateFieldWidget(const QString& fieldId, const QString& text);

	deck::SessionController* m_controller;
	QString m_sessionKey;
	QString m_draftId;
	DrawingCanvas* m_canvas = nullptr;
	QLabel* m_captureStatus = nullptr;
	QPushButton* m_retryCapture = nullptr;
	QLineEdit* m_title = nullptr;
	QPlainTextEdit* m_comments = nullptr;
	QPushButton* m_dictate = nullptr;
	QLabel* m_dictateState = nullptr;
	QToolButton* m_detailsToggle = nullptr;
	QWidget* m_details = nullptr;
	QLineEdit* m_severity = nullptr;
	QLineEdit* m_system = nullptr;
	QPlainTextEdit* m_steps = nullptr;
	QPlainTextEdit* m_expected = nullptr;
	QPlainTextEdit* m_actual = nullptr;
	QListWidget* m_takes = nullptr;
	QPushButton* m_retryTake = nullptr;
	QPushButton* m_reviewTake = nullptr;
	QCheckBox* m_resumeCheck = nullptr;
	QLabel* m_resumeCue = nullptr;
	QLabel* m_message = nullptr;
	QString m_loadedPath;
	QString m_loadedCapturedAt;
	QString m_retryTakeId;
	QString m_reviewTakeId;
	bool m_loading = false;
};
