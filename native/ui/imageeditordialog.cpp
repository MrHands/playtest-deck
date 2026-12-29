#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include "drawingcanvas.hpp"
#include "imageeditordialog.hpp"

ImageEditorDialog::ImageEditorDialog(
	const QImage& original, const QVector<deck::Stroke>& initialStrokes, QWidget* parent
)
	: QDialog(parent)
{
	setWindowTitle(QStringLiteral("Draw and save"));
	setModal(true);
	resize(980, 700);
	auto* layout = new QVBoxLayout(this);
	auto* notice = new QLabel(QStringLiteral(
		"Draw freehand marks on the cropped original. Save writes a new marked revision; Cancel "
		"leaves the existing image untouched."
	));
	notice->setWordWrap(true);
	layout->addWidget(notice);
	m_canvas = new DrawingCanvas(original, this);
	m_canvas->setStrokes(initialStrokes);
	layout->addWidget(m_canvas, 1);
	auto* tools = new QHBoxLayout;
	tools->addWidget(new QLabel(QStringLiteral("Colour:")));
	const QList<QPair<QString, QColor>> colors{
		{QStringLiteral("Red"), QColor(QStringLiteral("#ff3b6b"))},
		{QStringLiteral("Yellow"), QColor(QStringLiteral("#ffd23f"))},
		{QStringLiteral("Blue"), QColor(QStringLiteral("#3bc9ff"))},
		{QStringLiteral("Green"), QColor(QStringLiteral("#7dff8a"))},
		{QStringLiteral("White"), QColor(QStringLiteral("#ffffff"))}
	};
	for (const auto& entry : colors)
	{
		auto* button = new QPushButton(entry.first);
		button->setStyleSheet(
			QStringLiteral("background: %1; color: #111520; padding: 6px 10px; border-radius: 6px;")
				.arg(entry.second.name())
		);
		connect(
			button,
			&QPushButton::clicked,
			this,
			[this, color = entry.second]()
			{
				m_canvas->setPenColor(color);
			}
		);
		tools->addWidget(button);
	}
	tools->addWidget(new QLabel(QStringLiteral("Width:")));
	m_width = new QSpinBox;
	m_width->setRange(1, 64);
	m_width->setValue(4);
	connect(
		m_width,
		qOverload<int>(&QSpinBox::valueChanged),
		this,
		[this](int value)
		{
			m_canvas->setPenWidth(value);
		}
	);
	tools->addWidget(m_width);
	auto* undo = new QPushButton(QStringLiteral("Undo"));
	auto* redo = new QPushButton(QStringLiteral("Redo"));
	auto* clear = new QPushButton(QStringLiteral("Clear"));
	connect(undo, &QPushButton::clicked, m_canvas, &DrawingCanvas::undo);
	connect(redo, &QPushButton::clicked, m_canvas, &DrawingCanvas::redo);
	connect(clear, &QPushButton::clicked, m_canvas, &DrawingCanvas::clearStrokes);
	tools->addWidget(undo);
	tools->addWidget(redo);
	tools->addWidget(clear);
	tools->addStretch(1);
	layout->addLayout(tools);
	auto* buttons = new QDialogButtonBox;
	auto* save = buttons->addButton(QStringLiteral("Save drawing"), QDialogButtonBox::AcceptRole);
	auto* cancel = buttons->addButton(QStringLiteral("Cancel"), QDialogButtonBox::RejectRole);
	save->setDefault(true);
	layout->addWidget(buttons);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
	connect(
		m_canvas,
		&DrawingCanvas::historyChanged,
		this,
		[undo, redo, clear, canvas = m_canvas]()
		{
			undo->setEnabled(canvas->canUndo());
			redo->setEnabled(canvas->canRedo());
			clear->setEnabled(!canvas->strokes().isEmpty());
		}
	);
	undo->setEnabled(m_canvas->canUndo());
	redo->setEnabled(m_canvas->canRedo());
	clear->setEnabled(!m_canvas->strokes().isEmpty());
}

QVector<deck::Stroke> ImageEditorDialog::strokes() const
{
	return m_canvas->strokes();
}

QImage ImageEditorDialog::renderedImage() const
{
	return m_canvas->renderedImage();
}
