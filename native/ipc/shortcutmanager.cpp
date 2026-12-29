#include <QCoreApplication>
#include <QGuiApplication>
#include <QKeyCombination>
#include <QKeySequence>

#include "shortcutmanager.hpp"

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace deck
{
	namespace
	{
#ifdef Q_OS_WIN
		UINT nativeModifiers(Qt::KeyboardModifiers modifiers)
		{
			UINT result = 0;
			if (modifiers & Qt::ControlModifier)
			{
				result |= MOD_CONTROL;
			}
			if (modifiers & Qt::AltModifier)
			{
				result |= MOD_ALT;
			}
			if (modifiers & Qt::ShiftModifier)
			{
				result |= MOD_SHIFT;
			}
			if (modifiers & Qt::MetaModifier)
			{
				result |= MOD_WIN;
			}
			return result;
		}

		UINT nativeVirtualKey(Qt::Key key, bool& supported)
		{
			supported = true;
			if (key >= Qt::Key_A && key <= Qt::Key_Z)
			{
				return static_cast<UINT>('A' + (key - Qt::Key_A));
			}
			if (key >= Qt::Key_0 && key <= Qt::Key_9)
			{
				return static_cast<UINT>('0' + (key - Qt::Key_0));
			}
			if (key >= Qt::Key_F1 && key <= Qt::Key_F24)
			{
				return static_cast<UINT>(VK_F1 + (key - Qt::Key_F1));
			}
			switch (key)
			{
			case Qt::Key_Space:
				return VK_SPACE;
			case Qt::Key_Tab:
				return VK_TAB;
			case Qt::Key_Return:
			case Qt::Key_Enter:
				return VK_RETURN;
			case Qt::Key_Escape:
				return VK_ESCAPE;
			case Qt::Key_Insert:
				return VK_INSERT;
			case Qt::Key_Delete:
				return VK_DELETE;
			case Qt::Key_Home:
				return VK_HOME;
			case Qt::Key_End:
				return VK_END;
			case Qt::Key_PageUp:
				return VK_PRIOR;
			case Qt::Key_PageDown:
				return VK_NEXT;
			default:
				supported = false;
				return 0;
			}
		}
#endif
	} // namespace

	ShortcutManager::ShortcutManager(QObject* parent) : QObject(parent)
	{
		qApp->installNativeEventFilter(this);
	}

	ShortcutManager::~ShortcutManager()
	{
		releaseAll();
		if (qApp)
		{
			qApp->removeNativeEventFilter(this);
		}
	}

	bool ShortcutManager::addShortcut(
		const QString& id, const QString& sequenceText, const QString& command, QString* error
	)
	{
		ShortcutBinding binding;
		binding.m_id = id;
		binding.m_sequence = sequenceText;
		binding.m_command = command;
		const QString normalized = QKeySequence(sequenceText).toString();
		if (id.isEmpty() || normalized.isEmpty())
		{
			binding.m_error = QStringLiteral("Invalid shortcut id or key sequence");
			m_bindings.append(binding);
			if (error)
			{
				*error = binding.m_error;
			}
			return false;
		}
		for (const auto& existing : m_bindings)
		{
			if (QKeySequence(existing.m_sequence).toString() == normalized)
			{
				binding.m_error = QStringLiteral("Shortcut conflicts with an existing binding");
				m_bindings.append(binding);
				if (error)
				{
					*error = binding.m_error;
				}
				return false;
			}
		}
#ifdef Q_OS_WIN
		const QKeyCombination combination = QKeySequence(sequenceText)[0];
		bool supported = false;
		const UINT key = nativeVirtualKey(combination.key(), supported);
		const UINT modifiers = nativeModifiers(combination.keyboardModifiers());
		if (!supported || modifiers == 0)
		{
			binding.m_error = QStringLiteral("Shortcut needs a modifier plus a supported key");
			m_bindings.append(binding);
			if (error)
			{
				*error = binding.m_error;
			}
			return false;
		}
		const int nativeId = m_nextNativeId++;
		if (!RegisterHotKey(nullptr, nativeId, modifiers | MOD_NOREPEAT, key))
		{
			binding.m_error =
				QStringLiteral("Shortcut is already registered by another application or was denied"
				);
			m_bindings.append(binding);
			if (error)
			{
				*error = binding.m_error;
			}
			return false;
		}
		binding.m_available = true;
		binding.m_registered = true;
		binding.m_nativeId = nativeId;
		m_bindings.append(binding);
		return true;
#else
		binding.m_error = QStringLiteral(
			"Global shortcuts are unavailable on this display session; use the CLI instead"
		);
		m_bindings.append(binding);
		if (error)
		{
			*error = binding.m_error;
		}
		return false;
#endif
	}

	void ShortcutManager::removeShortcut(const QString& id)
	{
		for (int index = 0; index < m_bindings.size(); ++index)
		{
			if (m_bindings.at(index).m_id == id)
			{
#ifdef Q_OS_WIN
				if (m_bindings.at(index).m_registered)
				{
					UnregisterHotKey(nullptr, m_bindings.at(index).m_nativeId);
				}
#endif
				m_bindings.removeAt(index);
				break;
			}
		}
	}

	void ShortcutManager::start()
	{
		m_started = true;
	}

	void ShortcutManager::stop()
	{
		m_started = false;
		releaseAll();
	}

	void ShortcutManager::releaseAll()
	{
#ifdef Q_OS_WIN
		for (auto& binding : m_bindings)
		{
			if (binding.m_registered)
			{
				UnregisterHotKey(nullptr, binding.m_nativeId);
				binding.m_registered = false;
			}
		}
#endif
	}

	const QVector<ShortcutBinding>& ShortcutManager::bindings() const
	{
		return m_bindings;
	}

	bool
	ShortcutManager::nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result)
	{
		Q_UNUSED(eventType);
#ifdef Q_OS_WIN
		MSG* nativeMessage = static_cast<MSG*>(message);
		if (nativeMessage && nativeMessage->message == WM_HOTKEY)
		{
			const int nativeId = static_cast<int>(nativeMessage->wParam);
			for (const auto& binding : m_bindings)
			{
				if (binding.m_nativeId == nativeId)
				{
					if (m_started)
					{
						emit triggered(binding.m_id);
					}
					if (result)
					{
						*result = 0;
					}
					return true;
				}
			}
		}
#else
		Q_UNUSED(message);
		Q_UNUSED(result);
#endif
		return false;
	}
} // namespace deck
