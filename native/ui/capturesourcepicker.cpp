#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

#include "capturesourcepicker.hpp"

namespace
{
	bool sameSource(
		const deck::CaptureSourceOption& first, const deck::CaptureSourceOption& second
	)
	{
		if (first.m_kind != second.m_kind)
		{
			return false;
		}
		if ((first.m_kind == deck::CaptureSourceKind::NativeWindow ||
			 first.m_kind == deck::CaptureSourceKind::NativeDisplay) &&
			first.m_nativeId != 0 && second.m_nativeId != 0)
		{
			return first.m_nativeId == second.m_nativeId;
		}
		return first.m_hint == second.m_hint;
	}
} // namespace

CaptureSourcePicker::CaptureSourcePicker(
	const QVector<deck::CaptureSourceOption>& options, QWidget* parent
)
	: CaptureSourcePicker(options, std::nullopt, parent)
{
}

CaptureSourcePicker::CaptureSourcePicker(
	const QVector<deck::CaptureSourceOption>& options,
	const std::optional<deck::CaptureSourceOption>& preselected,
	QWidget* parent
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
	int preselectedRow = 0;
	if (preselected)
	{
		for (int index = 0; index < m_options.size(); ++index)
		{
			if (sameSource(m_options.at(index), *preselected))
			{
				preselectedRow = index;
				break;
			}
		}
	}
	if (!m_options.isEmpty())
	{
		m_list->setCurrentRow(preselectedRow);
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
