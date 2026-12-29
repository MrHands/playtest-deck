#pragma once

#include <QAbstractNativeEventFilter>
#include <QHash>
#include <QObject>
#include <QString>
#include <QVector>

namespace deck
{
	struct ShortcutBinding
	{
		QString m_id;
		QString m_sequence;
		QString m_command;
		bool m_available = false;
		bool m_registered = false;
		int m_nativeId = 0;
		QString m_error;
	};

	class ShortcutManager : public QObject, public QAbstractNativeEventFilter
	{
		Q_OBJECT
	public:
		explicit ShortcutManager(QObject* parent = nullptr);
		~ShortcutManager() override;

		bool addShortcut(
			const QString& id,
			const QString& sequence,
			const QString& command,
			QString* error = nullptr
		);
		void removeShortcut(const QString& id);
		void start();
		void stop();
		const QVector<ShortcutBinding>& bindings() const;

		bool
		nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;

	signals:
		void triggered(const QString& id);

	private:
		void releaseAll();

		QVector<ShortcutBinding> m_bindings;
		int m_nextNativeId = 1;
		bool m_started = false;
	};
} // namespace deck
