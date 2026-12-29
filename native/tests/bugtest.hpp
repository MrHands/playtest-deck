#pragma once

#include <QObject>

class BugTest : public QObject
{
	Q_OBJECT
private slots:
	void capturePrecedesDialogAndFailureStillAllowsSave();
	void repeatedBugFocusesDraftAndBlocksOtherCapture();
	void suspendsNoteAndResumesAsNewSegment();
	void deviceLossOrEndPreventsResume();
	void dictationBindsFieldPreservesTypingAndRetries();
	void saveWhileDictatingCommitsAfterPendingTake();
	void saveDraftReopensIntactAndDiscardCleansMedia();
	void draftRecoveryRestoresTextStrokesAndPendingTakes();
	void bugDialogIsApplicationModalAndDoesNotStartMicrophone();
};
