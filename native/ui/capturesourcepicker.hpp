#pragma once

#include <QDialog>
#include <QVector>
#include <optional>

#include "captureboundary.hpp"

class QListWidget;

class CaptureSourcePicker : public QDialog
{
	Q_OBJECT
public:
	explicit CaptureSourcePicker(
		const QVector<deck::CaptureSourceOption>& options, QWidget* parent = nullptr
	);
	CaptureSourcePicker(
		const QVector<deck::CaptureSourceOption>& options,
		const std::optional<deck::CaptureSourceOption>& preselected,
		QWidget* parent = nullptr
	);
	std::optional<deck::CaptureSourceOption> selectedSource() const;

private:
	QVector<deck::CaptureSourceOption> m_options;
	QListWidget* m_list;
};
