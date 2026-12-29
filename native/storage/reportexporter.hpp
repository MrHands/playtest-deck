#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QVector>
#include <functional>

#include "../core/sessionstate.hpp"

namespace deck
{
	class ReportExporter
	{
	public:
		using AtomicWriter =
			std::function<bool(const QString& path, const QByteArray& bytes, QString* error)>;

		void setAtomicWriter(AtomicWriter writer);
		bool exportSession(
			const SessionState& session,
			const QString& directory,
			const QVector<QJsonObject>& rawObservations = {},
			QString* error = nullptr
		) const;

		static QString renderMarkdown(const SessionState& session);
		static QByteArray renderJsonLines(
			const SessionState& session, const QVector<QJsonObject>& rawObservations = {}
		);

	private:
		AtomicWriter m_writer;
	};
} // namespace deck
