#pragma once

#include <QAudio>
#include <QAudioFormat>
#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>
#include <QVector>

class QAudioSource;
class QIODevice;
class QMediaDevices;
class QSaveFile;
class QTimer;

namespace deck
{
	struct AudioInputDevice
	{
		QString m_id;
		QString m_description;
		bool m_isDefault = false;
	};

	class AudioRecorder : public QObject
	{
		Q_OBJECT
	public:
		explicit AudioRecorder(QObject* parent = nullptr);
		~AudioRecorder() override;

		static QList<AudioInputDevice> inputDevices();
		static QByteArray wavHeader(
			quint32 dataBytes,
			quint32 sampleRate = 16000,
			quint16 channels = 1,
			quint16 bitsPerSample = 16
		);

		bool start(
			const QString& destination,
			const QString& inputDeviceId = QString(),
			int maxSeconds = 600,
			QString* error = nullptr
		);
		void stop();
		void setPaused(bool paused);
		bool isRecording() const;
		bool isPaused() const;
		QString destination() const;

	signals:
		void recordingStarted();
		void recordingFinished(bool audioAvailable, const QString& audioPath, const QString& error);
		void levelChanged(qreal level);
		void pausedChanged(bool paused);

	private slots:
		void onReadyRead();
		void onAudioStateChanged(QAudio::State state);
		void onAudioInputsChanged();
		void onMaxDurationReached();

	private:
		void finalize(bool success, const QString& error);
		void closeAudio();
		void appendConverted(const QByteArray& input);

		QAudioSource* m_source = nullptr;
		QIODevice* m_io = nullptr;
		QMediaDevices* m_devices = nullptr;
		QSaveFile* m_file = nullptr;
		QTimer* m_maxTimer = nullptr;
		QString m_selectedDeviceId;
		QString m_destination;
		QVector<float> m_sampleBuffer;
		QAudioFormat m_inputFormat;
		double m_resampleCursor = 0.0;
		int m_inputRate = 16000;
		int m_inputChannels = 1;
		double m_inputStep = 1.0;
		quint64 m_writtenBytes = 0;
		QByteArray m_headerPlaceholder;
		QString m_error;
		qreal m_level = 0.0;
		qint64 m_lastLevelMs = 0;
		bool m_recording = false;
		bool m_paused = false;
		bool m_stopping = false;
	};
} // namespace deck
