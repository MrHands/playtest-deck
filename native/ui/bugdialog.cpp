#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTextCursor>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include "bugdialog.hpp"
#include "drawingcanvas.hpp"

BugDialog::BugDialog(
	deck::SessionController* controller,
	const QString& sessionKey,
	const QString& draftId,
	QWidget* parent
)
	: QDialog(parent), m_controller(controller), m_sessionKey(sessionKey), m_draftId(draftId)
{
	setWindowTitle(QStringLiteral("Report bug"));
	setWindowModality(Qt::ApplicationModal);
	setAttribute(Qt::WA_DeleteOnClose);
	resize(980, 860);
	auto* layout = new QVBoxLayout(this);
	auto* notice = new QLabel(QStringLiteral(
		"The frozen capture was requested when Bug was pressed. Dictation belongs only to this "
		"bug draft."
	));
	notice->setWordWrap(true);
	layout->addWidget(notice);
	m_captureStatus = new QLabel;
	m_captureStatus->setWordWrap(true);
	m_captureStatus->setStyleSheet(QStringLiteral(
		"color: #ffffff; background-color: #7a1c14; border-radius: 4px; padding: 4px;"
	));
	layout->addWidget(m_captureStatus);
	m_canvas = new DrawingCanvas(QImage(), this);
	layout->addWidget(m_canvas, 1);
	m_retryCapture = new QPushButton(QStringLiteral("Retry capture"));
	layout->addWidget(m_retryCapture, 0, Qt::AlignLeft);

	auto* titleRow = new QHBoxLayout;
	titleRow->addWidget(new QLabel(QStringLiteral("Title:")));
	m_title = new QLineEdit;
	m_title->setPlaceholderText(QStringLiteral("Optional title"));
	titleRow->addWidget(m_title, 1);
	layout->addLayout(titleRow);

	auto* commentsRow = new QHBoxLayout;
	commentsRow->addWidget(new QLabel(QStringLiteral("Comments:")));
	m_dictateState = new QLabel;
	commentsRow->addWidget(m_dictateState);
	commentsRow->addStretch(1);
	m_dictate = new QPushButton(QStringLiteral("Dictate"));
	commentsRow->addWidget(m_dictate);
	layout->addLayout(commentsRow);
	m_comments = new QPlainTextEdit;
	m_comments->setPlaceholderText(QStringLiteral("Describe the bug, or dictate into this field."));
	m_comments->setMinimumHeight(120);
	layout->addWidget(m_comments);

	m_detailsToggle = new QToolButton;
	m_detailsToggle->setText(QStringLiteral("Details"));
	m_detailsToggle->setCheckable(true);
	m_detailsToggle->setArrowType(Qt::RightArrow);
	m_detailsToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
	layout->addWidget(m_detailsToggle, 0, Qt::AlignLeft);
	m_details = new QWidget;
	auto* detailsForm = new QFormLayout(m_details);
	m_severity = new QLineEdit;
	m_system = new QLineEdit;
	m_steps = new QPlainTextEdit;
	m_steps->setMaximumHeight(80);
	m_expected = new QPlainTextEdit;
	m_expected->setMaximumHeight(80);
	m_actual = new QPlainTextEdit;
	m_actual->setMaximumHeight(80);
	detailsForm->addRow(QStringLiteral("Severity"), m_severity);
	detailsForm->addRow(QStringLiteral("System"), m_system);
	detailsForm->addRow(QStringLiteral("Steps"), m_steps);
	detailsForm->addRow(QStringLiteral("Expected"), m_expected);
	detailsForm->addRow(QStringLiteral("Actual"), m_actual);
	m_details->setVisible(false);
	layout->addWidget(m_details);

	m_resumeCheck = new QCheckBox(QStringLiteral("Resume note after closing"));
	m_resumeCue = new QLabel;
	m_resumeCue->setWordWrap(true);
	layout->addWidget(m_resumeCheck);
	layout->addWidget(m_resumeCue);

	layout->addWidget(new QLabel(QStringLiteral("Dictation takes")));
	m_takes = new QListWidget;
	m_takes->setMaximumHeight(120);
	layout->addWidget(m_takes);
	auto* takeButtons = new QHBoxLayout;
	m_retryTake = new QPushButton(QStringLiteral("Retry failed take"));
	m_reviewTake = new QPushButton(QStringLiteral("Insert reviewed transcript"));
	takeButtons->addWidget(m_retryTake);
	takeButtons->addWidget(m_reviewTake);
	takeButtons->addStretch(1);
	layout->addLayout(takeButtons);

	m_message = new QLabel;
	m_message->setWordWrap(true);
	m_message->setStyleSheet(QStringLiteral(
		"color: #ffffff; background-color: #7a1c14; border-radius: 4px; padding: 6px; "
		"font-weight: 600;"
	));
	layout->addWidget(m_message);

	auto* buttons = new QDialogButtonBox;
	auto* saveBug = buttons->addButton(QStringLiteral("Save Bug"), QDialogButtonBox::AcceptRole);
	auto* saveDraft =
		buttons->addButton(QStringLiteral("Save Draft"), QDialogButtonBox::ActionRole);
	auto* discard =
		buttons->addButton(QStringLiteral("Discard"), QDialogButtonBox::DestructiveRole);
	buttons->addButton(QStringLiteral("Cancel"), QDialogButtonBox::RejectRole);
	layout->addWidget(buttons);

	m_loading = true;
	connect(
		m_detailsToggle,
		&QToolButton::toggled,
		this,
		[this](bool checked)
		{
			m_detailsToggle->setArrowType(checked ? Qt::DownArrow : Qt::RightArrow);
			m_details->setVisible(checked);
		}
	);
	connect(
		m_title,
		&QLineEdit::textEdited,
		this,
		[this](const QString& text)
		{
			if (!m_loading)
			{
				m_controller->updateDraftField(m_draftId, QStringLiteral("title"), text);
			}
		}
	);
	connect(
		m_comments,
		&QPlainTextEdit::textChanged,
		this,
		[this]()
		{
			if (!m_loading)
			{
				m_controller->updateDraftField(
					m_draftId, QStringLiteral("comments"), m_comments->toPlainText()
				);
			}
		}
	);
	const QList<QPair<QLineEdit*, QString>> lineFields{
		{m_severity, QStringLiteral("severity")}, {m_system, QStringLiteral("system")}
	};
	for (const auto& entry : lineFields)
	{
		connect(
			entry.first,
			&QLineEdit::textEdited,
			this,
			[this, fieldId = entry.second](const QString& text)
			{
				if (!m_loading)
				{
					m_controller->updateDraftField(m_draftId, fieldId, text);
				}
			}
		);
	}
	const QList<QPair<QPlainTextEdit*, QString>> textFields{
		{m_steps, QStringLiteral("steps")},
		{m_expected, QStringLiteral("expected")},
		{m_actual, QStringLiteral("actual")}
	};
	for (const auto& entry : textFields)
	{
		connect(
			entry.first,
			&QPlainTextEdit::textChanged,
			this,
			[this, fieldId = entry.second, edit = entry.first]()
			{
				if (!m_loading)
				{
					m_controller->updateDraftField(m_draftId, fieldId, edit->toPlainText());
				}
			}
		);
	}
	connect(
		m_resumeCheck,
		&QCheckBox::toggled,
		this,
		[this](bool checked)
		{
			if (!m_loading)
			{
				m_controller->setDraftResumeAfterClosing(m_draftId, checked);
			}
		}
	);
	connect(m_dictate, &QPushButton::clicked, this, &BugDialog::onDictate);
	connect(m_retryCapture, &QPushButton::clicked, this, &BugDialog::onRetryCapture);
	connect(saveBug, &QPushButton::clicked, this, &BugDialog::onSaveBug);
	connect(saveDraft, &QPushButton::clicked, this, &BugDialog::onSaveDraft);
	connect(discard, &QPushButton::clicked, this, &BugDialog::onDiscard);
	connect(m_retryTake, &QPushButton::clicked, this, &BugDialog::onRetryTake);
	connect(m_reviewTake, &QPushButton::clicked, this, &BugDialog::onReviewTake);
	connect(
		m_controller,
		&deck::SessionController::draftUpdated,
		this,
		[this](const QString&, const QString& draftId)
		{
			if (draftId == m_draftId)
			{
				refreshFromState();
			}
		}
	);
	connect(
		m_controller,
		&deck::SessionController::draftTakeUpdated,
		this,
		[this](const QString&, const QString& draftId, const QString&)
		{
			if (draftId == m_draftId)
			{
				refreshFromState();
			}
		}
	);
	m_loading = false;
	refreshFromState();
	QTimer::singleShot(
		0,
		m_comments,
		[this]
		{
			m_comments->setFocus(Qt::OtherFocusReason);
		}
	);
}

QString BugDialog::draftId() const
{
	return m_draftId;
}

const deck::BugDraft* BugDialog::currentDraft() const
{
	const auto* session = m_controller->store()->session(m_sessionKey);
	return session ? session->draft(m_draftId) : nullptr;
}

void BugDialog::updateFieldWidget(const QString&, const QString&)
{
}

void BugDialog::refreshFromState()
{
	const deck::BugDraft* draft = currentDraft();
	if (!draft)
	{
		return;
	}
	m_loading = true;
	const auto* session = m_controller->store()->session(m_sessionKey);
	if (session)
	{
		const QString capturePath = draft->m_capture.m_path;
		const bool saved = draft->m_capture.m_status == QStringLiteral("saved");
		const QString absolute = saved && session
			? m_controller->store()->absoluteMediaPath(*session, capturePath)
			: QString();
		if (saved && QFileInfo::exists(absolute))
		{
			if (m_loadedPath != capturePath || m_loadedCapturedAt != draft->m_capture.m_capturedAt)
			{
				QImage image(absolute);
				m_canvas->setOriginalImage(image);
				m_canvas->setStrokes(draft->m_capture.m_strokes);
				m_loadedPath = capturePath;
				m_loadedCapturedAt = draft->m_capture.m_capturedAt;
			}
			m_canvas->setVisible(true);
			m_retryCapture->setVisible(false);
			m_captureStatus->setText(QStringLiteral("Frozen capture: %1 × %2 source pixels")
										 .arg(draft->m_capture.m_width)
										 .arg(draft->m_capture.m_height));
			m_captureStatus->setStyleSheet(QStringLiteral("color: #baff68;"));
		}
		else
		{
			m_canvas->setVisible(false);
			m_retryCapture->setVisible(true);
			const QString message = draft->m_capture.m_status == QStringLiteral("pending")
				? QStringLiteral("Waiting for the frozen capture…")
				: QStringLiteral("Capture unavailable: ") +
					(draft->m_capture.m_error.isEmpty()
						 ? QStringLiteral("the original instant is unavailable")
						 : draft->m_capture.m_error);
			m_captureStatus->setText(QStringLiteral("⚠ ") + message);
			m_captureStatus->setStyleSheet(QStringLiteral(
				"color: #ffffff; background-color: #7a1c14; border-radius: 4px; padding: 4px;"
			));
			m_retryCapture->setEnabled(draft->m_capture.m_status != QStringLiteral("pending"));
		}
	}
	if (m_title->text() != draft->m_title)
	{
		m_title->setText(draft->m_title);
	}
	const QString commentsText = draft->m_comments;
	if (m_comments->toPlainText() != commentsText)
	{
		const int position = qMin(m_comments->textCursor().position(), commentsText.size());
		m_comments->setPlainText(commentsText);
		QTextCursor cursor = m_comments->textCursor();
		cursor.setPosition(position);
		m_comments->setTextCursor(cursor);
	}
	if (m_severity->text() != draft->m_details.m_severity)
	{
		m_severity->setText(draft->m_details.m_severity);
	}
	if (m_system->text() != draft->m_details.m_system)
	{
		m_system->setText(draft->m_details.m_system);
	}
	if (m_steps->toPlainText() != draft->m_details.m_steps)
	{
		m_steps->setPlainText(draft->m_details.m_steps);
	}
	if (m_expected->toPlainText() != draft->m_details.m_expected)
	{
		m_expected->setPlainText(draft->m_details.m_expected);
	}
	if (m_actual->toPlainText() != draft->m_details.m_actual)
	{
		m_actual->setPlainText(draft->m_details.m_actual);
	}
	const bool hasSuspended = !draft->m_suspendedObservationId.isEmpty();
	m_resumeCheck->setVisible(hasSuspended);
	m_resumeCue->setVisible(hasSuspended);
	if (hasSuspended)
	{
		{
			QSignalBlocker blocker(m_resumeCheck);
			m_resumeCheck->setChecked(draft->m_resumeAfterClosing);
		}
		m_resumeCue->setText(
			QStringLiteral("Note #%1 is paused. %2")
				.arg(draft->m_suspendedObservationId)
				.arg(
					draft->m_resumeAfterClosing
						? QStringLiteral(
							  "Recording will resume as a new segment after closing if the "
							  "session is still active."
						  )
						: QStringLiteral("Recording will not resume after closing.")
				)
		);
	}
	QString activeTakeId;
	QString takeState = QStringLiteral("Ready");
	const deck::TakeRecord* failedTake = nullptr;
	const deck::TakeRecord* reviewTake = nullptr;
	m_takes->clear();
	for (const auto& take : draft->m_takes)
	{
		const QString label =
			QStringLiteral("%1 · %2%3")
				.arg(take.m_fieldId)
				.arg(take.m_status)
				.arg(
					take.m_transcript.isEmpty()
						? take.m_error.isEmpty() ? QString() : QStringLiteral(" · ") + take.m_error
						: QStringLiteral(" · ") + take.m_transcript
				);
		m_takes->addItem(label);
		if (take.m_status == QStringLiteral("recording") ||
			take.m_status == QStringLiteral("stopping"))
		{
			activeTakeId = take.m_id;
			takeState = take.m_status == QStringLiteral("stopping")
				? QStringLiteral("Stopping…")
				: QStringLiteral("Recording… press Dictate again to stop");
		}
		else if (take.m_status == QStringLiteral("queued") ||
				 take.m_status == QStringLiteral("transcribing"))
		{
			takeState = QStringLiteral("Transcribing…");
		}
		if (take.m_status == QStringLiteral("failed") && take.m_audioAvailable)
		{
			failedTake = &take;
		}
		if (take.m_needsReview && !take.m_transcript.isEmpty())
		{
			reviewTake = &take;
		}
	}
	m_dictateState->setText(takeState);
	m_dictate->setText(
		activeTakeId.isEmpty() ? QStringLiteral("Dictate") : QStringLiteral("Stop dictation")
	);
	m_dictate->setEnabled(takeState != QStringLiteral("Stopping…"));
	m_retryTake->setEnabled(failedTake != nullptr);
	m_retryTakeId = failedTake ? failedTake->m_id : QString();
	m_reviewTake->setEnabled(reviewTake != nullptr);
	m_reviewTakeId = reviewTake ? reviewTake->m_id : QString();
	m_loading = false;
}

void BugDialog::updateStrokes()
{
	if (m_canvas->isVisible() && !m_canvas->originalImage().isNull())
	{
		m_controller->updateDraftStrokes(m_draftId, m_canvas->strokes());
	}
}

void BugDialog::onDictate()
{
	const deck::BugDraft* draft = currentDraft();
	if (!draft)
	{
		return;
	}
	bool active = false;
	for (const auto& take : draft->m_takes)
	{
		if (take.m_status == QStringLiteral("recording") ||
			take.m_status == QStringLiteral("stopping"))
		{
			active = true;
			break;
		}
	}
	deck::Command command;
	command.m_type =
		active ? deck::CommandType::StopFieldDictation : deck::CommandType::DictateField;
	command.m_project =
		m_controller->activeSession() ? m_controller->activeSession()->m_project : QString();
	command.m_draftId = m_draftId;
	command.m_fieldId = QStringLiteral("comments");
	command.m_insertionPosition = m_comments->textCursor().position();
	const auto result = m_controller->execute(command);
	if (!result.m_accepted)
	{
		m_message->setText(QStringLiteral("⚠ ") + result.m_error);
	}
	refreshFromState();
}

void BugDialog::onRetryCapture()
{
	if (!m_controller->retryDraftCapture(m_draftId))
	{
		m_message->setText(
			m_controller->isCaptureAreaSelectionActive()
				? QStringLiteral("⚠ Finish or cancel the capture area selection first.")
				: QStringLiteral("⚠ Capture is already in progress.")
		);
	}
	refreshFromState();
}

void BugDialog::onSaveBug()
{
	updateStrokes();
	deck::Command command;
	command.m_type = deck::CommandType::SaveBug;
	command.m_draftId = m_draftId;
	const auto result = m_controller->execute(command);
	if (!result.m_accepted)
	{
		m_message->setText(QStringLiteral("⚠ ") + result.m_error);
		return;
	}
	accept();
}

void BugDialog::onSaveDraft()
{
	updateStrokes();
	deck::Command command;
	command.m_type = deck::CommandType::SaveBugDraft;
	command.m_draftId = m_draftId;
	const auto result = m_controller->execute(command);
	if (!result.m_accepted)
	{
		m_message->setText(QStringLiteral("⚠ ") + result.m_error);
		return;
	}
	accept();
}

void BugDialog::onDiscard()
{
	deck::Command command;
	command.m_type = deck::CommandType::DiscardBugDraft;
	command.m_draftId = m_draftId;
	m_controller->execute(command);
	accept();
}

void BugDialog::onRetryTake()
{
	if (!m_retryTakeId.isEmpty())
	{
		m_controller->retryDraftTake(m_draftId, m_retryTakeId);
		refreshFromState();
	}
}

void BugDialog::onReviewTake()
{
	if (m_reviewTakeId.isEmpty())
	{
		return;
	}
	const deck::BugDraft* draft = currentDraft();
	if (!draft)
	{
		return;
	}
	const deck::TakeRecord* take = nullptr;
	for (const auto& candidate : draft->m_takes)
	{
		if (candidate.m_id == m_reviewTakeId)
		{
			take = &candidate;
			break;
		}
	}
	if (!take)
	{
		return;
	}
	int position = 0;
	if (take->m_fieldId == QStringLiteral("comments"))
	{
		position = m_comments->textCursor().position();
	}
	else
	{
		position = take->m_insertionPosition;
	}
	m_controller->reviewDraftTake(m_draftId, m_reviewTakeId, position);
	refreshFromState();
}
