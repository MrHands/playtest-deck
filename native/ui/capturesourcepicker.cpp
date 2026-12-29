#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

#include "capturesourcepicker.hpp"

CaptureSourcePicker::CaptureSourcePicker(
	const QVector<deck::CaptureSourceOption>& options, QWidget* parent
)
	: QDialog(parent), m_options(options)
{
	setWindowTitle(QStringLiteral("Choose capture source"));
	setModal(true);
	resize(520, 380);
	auto* layout = new QVBoxLayout(this);
	auto* notice = new QLabel(QStringLiteral(
		"Choose one display or window. The first capture freezes its frame so you can confirm a "
		"source-pixel rectangle; later captures reuse that saved boundary for this project."
	));
	notice->setWordWrap(true);
	layout->addWidget(notice);
	m_list = new QListWidget;
	for (const auto& option : m_options)
	{
		auto* item = new QListWidgetItem(option.m_label, m_list);
		item->setToolTip(option.m_hint);
	}
	if (!m_options.isEmpty())
	{
		m_list->setCurrentRow(0);
	}
	layout->addWidget(m_list, 1);
	auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(
		m_list,
		&QListWidget::itemDoubleClicked,
		this,
		[this](QListWidgetItem*)
		{
			accept();
		}
	);
	layout->addWidget(buttons);
}

std::optional<deck::CaptureSourceOption> CaptureSourcePicker::selectedSource() const
{
	const int row = m_list->currentRow();
	if (row < 0 || row >= m_options.size())
	{
		return std::nullopt;
	}
	return m_options.at(row);
}
