#pragma once

#include <QObject>

class SessionTest : public QObject
{
	Q_OBJECT
private slots:
	void startEndRejectionsAndSessionNumbering();
	void reverseCaptureCompletionsPreserveOwnershipAndOrder();
	void lateCaptureAfterNewSessionStaysWithOriginalOwner();
	void successiveSessionsSettleOwnMediaJobs();
	void recoveredTranscriptionsWithLegacyJobIdsStayWithOwner();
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
	void projectLifecycleRetiresIdsAndKeepsHistory();
	void projectValidationBoundariesAndUnknownSettings();
	void retainedPromptUsedOnRetryAfterProjectEdit();
	void controllerImportLegacyConfigurationIsExplicit();
	void recoveryFinalizesInterruptedRecordingSession();
	void recordingSettingsUpdatePersistsDevice();
	void projectBoundariesPersist();
	void sessionStoreSingleWriterLock();
	void recoveryRepairsPendingWorkAndLeavesLegacyUntouched();
	void recoveryPreservesPreviousStateOnWriteFailure();
	void finalizeSaveFailureKeepsRecoverableState();
	void retrySaveCompletesFinalizationOnce();
	void bugDraftSaveFailureDoesNotClaimSuccess();
	void mediaEditSaveFailureRollsBackAndRetries();
	void observationTextSaveFailureRollsBackAndRetries();
	void shutdownWaitsForDelayedWritesAndRecovers();
	void gitProviderReportsMissingGitExplicitly();
	void projectConflictAllowsSettingsAfterOrphanedRestart();
	void projectConflictKeepsLiveGitAndRecoveryProtected();
	void projectConflictKeepsTranscriptionAndDraftProtected();
	void captureAreaSelectionBlocksCaptureCommands();
};
