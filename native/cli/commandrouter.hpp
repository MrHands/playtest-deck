#pragma once

#include <QJsonObject>
#include <functional>

#include "../core/sessioncontroller.hpp"

namespace deck
{
	class CommandRouter
	{
	public:
		explicit CommandRouter(SessionController* controller);
		void setReportHandler(std::function<QJsonObject()> handler);
		QJsonObject handle(const QJsonObject& request);

	private:
		SessionController* m_controller;
		std::function<QJsonObject()> m_reportHandler;
	};
} // namespace deck
