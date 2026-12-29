#pragma once

#include <QObject>

class ReportTest : public QObject
{
	Q_OBJECT
private slots:
	void legacyFixturesReadOnlyAndRejectUnknownOrUnsafe();
	void legacyReportsMatchSpecificationAndKeepSourceFiles();
	void schema3ExportExcludesDraftsAndRebuildsAfterFailure();
};
