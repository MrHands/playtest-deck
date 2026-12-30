#pragma once

#include <QObject>

class SessionTest : public QObject
{
	Q_OBJECT
private slots:
	void startEndRejectionsAndSessionNumbering();
	void reverseCaptureCompletionsPreserveOwnershipAndOrder();
	void lateCaptureAfterNewSessionStaysWithOriginalOwner();
	void attachmentWindowExcludesStoppingQueuedAndTranscribing();
	void finalizationWaitsForCaptureAndTranscriptionSettlement();
	void recordingFailureAndRetryKeepEvidence();
	void audioOnlyProducesNoScreenshots();
	void failedCaptureWithSuccessfulSpeechKeepsBoth();
	void reverseTranscriptionCompletionsKeepOwnership();
	void drawAndSaveCommitsMarkedRevisionAndSurvivesReopen();
	void cancelledDrawDropsOnlyDraftAndKeepsIdsUnique();
	void idempotentRequestIdsDoNotRetoggle();
	void projectStoreValidationAndLegacyIsolation();
	void projectStoreEnsuresDefaultProject();
	void projectBoundariesPersist();
	void sessionStoreSingleWriterLock();
	void recoveryRepairsPendingWorkAndLeavesLegacyUntouched();
	void recoveryPreservesPreviousStateOnWriteFailure();
	void gitProviderReportsMissingGitExplicitly();
};
