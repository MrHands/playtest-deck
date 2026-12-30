#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSource>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QIODevice>
#include <QMediaDevices>
#include <QSaveFile>
#include <QTimer>
#include <QtEndian>
#include <cmath>
#include <cstring>

#include "audiorecorder.hpp"

namespace deck
{
	namespace
	{
		constexpr int c_targetRate = 16000;
		constexpr int c_headerBytes = 44;

		qint16 floatToSample(float value)
		{
			const float clamped = qBound(-1.0f, value, 1.0f);
			return static_cast<qint16>(qRound(clamped * 32767.0f));
		}

		void appendLittle16(QByteArray& out, quint16 value)
		{
			char bytes[2];
			qToLittleEndian(value, bytes);
			out.append(bytes, 2);
		}

		void appendLittle32(QByteArray& out, quint32 value)
		{
			char bytes[4];
			qToLittleEndian(value, bytes);
			out.append(bytes, 4);
		}

		QString audioErrorText(QAudio::Error error)
		{
			switch (error)
			{
			case QAudio::OpenError:
				return QStringLiteral("Microphone could not be opened");
			case QAudio::IOError:
				return QStringLiteral("Microphone read failed or device was disconnected");
			case QAudio::UnderrunError:
				return QStringLiteral("Microphone did not provide audio in time");
			case QAudio::FatalError:
				return QStringLiteral("Microphone device is no longer available");
			default:
				return QStringLiteral("Microphone stopped unexpectedly");
			}
		}
	} // namespace

	AudioRecorder::AudioRecorder(QObject* parent) : QObject(parent)
	{
		m_maxTimer = new QTimer(this);
		m_maxTimer->setSingleShot(true);
		connect(m_maxTimer, &QTimer::timeout, this, &AudioRecorder::onMaxDurationReached);
		m_devices = new QMediaDevices(this);
		connect(
			m_devices,
			&QMediaDevices::audioInputsChanged,
			this,
			&AudioRecorder::onAudioInputsChanged
		);
	}

	AudioRecorder::~AudioRecorder()
	{
		closeAudio();
		if (m_file)
		{
			m_file->cancelWriting();
			delete m_file;
			m_file = nullptr;
		}
	}

	QList<AudioInputDevice> AudioRecorder::inputDevices()
	{
		QList<AudioInputDevice> devices;
		const QAudioDevice defaultDevice = QMediaDevices::defaultAudioInput();
		for (const QAudioDevice& device : QMediaDevices::audioInputs())
		{
			AudioInputDevice item;
			item.m_id = QString::fromUtf8(device.id());
			item.m_description = device.description();
			item.m_isDefault = !defaultDevice.isNull() && device.id() == defaultDevice.id();
			devices.append(item);
		}
		return devices;
	}

	QByteArray AudioRecorder::wavHeader(
		quint32 dataBytes, quint32 sampleRate, quint16 channels, quint16 bitsPerSample
	)
	{
		if (sampleRate == 0 || channels == 0 || bitsPerSample == 0 || dataBytes > 0xFFFFFFFFu - 36u)
		{
			return {};
		}
		const quint32 blockAlign = channels * bitsPerSample / 8;
		const quint32 byteRate = sampleRate * blockAlign;
		QByteArray header;
		header.reserve(c_headerBytes);
		header.append("RIFF", 4);
		appendLittle32(header, 36u + dataBytes);
		header.append("WAVE", 4);
		header.append("fmt ", 4);
		appendLittle32(header, 16);
		appendLittle16(header, 1);
		appendLittle16(header, channels);
		appendLittle32(header, sampleRate);
		appendLittle32(header, byteRate);
		appendLittle16(header, static_cast<quint16>(blockAlign));
		appendLittle16(header, bitsPerSample);
		header.append("data", 4);
		appendLittle32(header, dataBytes);
		return header;
	}

	bool AudioRecorder::start(
		const QString& destination, const QString& inputDeviceId, int maxSeconds, QString* error
	)
	{
		if (m_recording)
		{
			if (error)
			{
				*error = QStringLiteral("A microphone recording is already active");
			}
			return false;
		}
		QAudioDevice device;
		if (inputDeviceId.isEmpty())
		{
			device = QMediaDevices::defaultAudioInput();
		}
		else
		{
			for (const QAudioDevice& candidate : QMediaDevices::audioInputs())
			{
				if (QString::fromUtf8(candidate.id()) == inputDeviceId)
				{
					device = candidate;
					break;
				}
			}
		}
		if (device.isNull())
		{
			if (error)
			{
				*error = QStringLiteral("Selected microphone is unavailable");
			}
			return false;
		}
		QAudioFormat format;
		format.setSampleRate(c_targetRate);
		format.setChannelCount(1);
		format.setSampleFormat(QAudioFormat::Int16);
		if (!device.isFormatSupported(format))
		{
			format = device.preferredFormat();
		}
		if (format.sampleRate() <= 0 || format.channelCount() <= 0 ||
			format.sampleFormat() == QAudioFormat::Unknown)
		{
			if (error)
			{
				*error = QStringLiteral("Microphone does not expose a usable audio format");
			}
			return false;
		}
		QDir().mkpath(QFileInfo(destination).absolutePath());
		m_file = new QSaveFile(destination);
		if (!m_file->open(QIODevice::WriteOnly))
		{
			const QString message = m_file->errorString();
			delete m_file;
			m_file = nullptr;
			if (error)
			{
				*error = QStringLiteral("Cannot open audio destination: ") + message;
			}
			return false;
		}
		m_headerPlaceholder = QByteArray(c_headerBytes, '\0');
		if (m_file->write(m_headerPlaceholder) != m_headerPlaceholder.size())
		{
			const QString message = m_file->errorString();
			m_file->cancelWriting();
			delete m_file;
			m_file = nullptr;
			if (error)
			{
				*error = QStringLiteral("Cannot write audio header: ") + message;
			}
			return false;
		}
		m_destination = destination;
		m_selectedDeviceId = QString::fromUtf8(device.id());
		m_inputFormat = format;
		m_inputRate = format.sampleRate();
		m_inputChannels = format.channelCount();
		m_inputStep = static_cast<double>(m_inputRate) / static_cast<double>(c_targetRate);
		m_resampleCursor = 0.0;
		m_sampleBuffer.clear();
		m_writtenBytes = 0;
		m_error.clear();
		m_paused = false;
		m_stopping = false;
		m_recording = true;
		m_source = new QAudioSource(device, format, this);
		connect(m_source, &QAudioSource::stateChanged, this, &AudioRecorder::onAudioStateChanged);
		m_io = m_source->start();
		if (!m_io || !m_recording)
		{
			const QString message =
				m_error.isEmpty() ? QStringLiteral("Microphone could not be started") : m_error;
			if (m_recording)
			{
				m_recording = false;
				closeAudio();
				if (m_file)
				{
					m_file->cancelWriting();
					delete m_file;
					m_file = nullptr;
				}
				m_destination.clear();
				if (error)
				{
					*error = message;
				}
			}
			else if (error && error->isEmpty())
			{
				*error = message;
			}
			return false;
		}
		connect(m_io, &QIODevice::readyRead, this, &AudioRecorder::onReadyRead);
		m_maxTimer->start(qBound(1, maxSeconds, 3600) * 1000);
		emit recordingStarted();
		return true;
	}

	void AudioRecorder::closeAudio()
	{
		if (m_maxTimer)
		{
			m_maxTimer->stop();
		}
		if (m_io)
		{
			m_io->disconnect(this);
			m_io = nullptr;
		}
		if (m_source)
		{
			m_source->disconnect(this);
			m_source->stop();
			m_source->deleteLater();
			m_source = nullptr;
		}
	}

	void AudioRecorder::finalize(bool success, const QString& error)
	{
		const bool wasRecording = m_recording;
		m_recording = false;
		m_stopping = true;
		closeAudio();
		m_stopping = false;
		m_paused = false;
		QString destination = m_destination;
		bool available = false;
		if (m_file)
		{
			if (m_writtenBytes > 0)
			{
				const QByteArray header = wavHeader(static_cast<quint32>(m_writtenBytes));
				if (!header.isEmpty() && m_file->seek(0) &&
					m_file->write(header) == header.size() && m_file->commit())
				{
					available = true;
				}
				else
				{
					m_file->cancelWriting();
					destination.clear();
				}
			}
			else
			{
				m_file->cancelWriting();
				destination.clear();
			}
			delete m_file;
			m_file = nullptr;
		}
		if (!wasRecording)
		{
			return;
		}
		m_destination.clear();
		m_selectedDeviceId.clear();
		m_sampleBuffer.clear();
		m_writtenBytes = 0;
		const QString finalError = !error.isEmpty() ? error
			: success && !available
			? QStringLiteral(
				  "Recording produced no usable audio; check the selected microphone in Settings"
			  )
			: QString();
		emit recordingFinished(available, available ? destination : QString(), finalError);
	}

	void AudioRecorder::stop()
	{
		if (!m_recording)
		{
			return;
		}
		if (!m_sampleBuffer.isEmpty())
		{
			// Flush the final buffered sample without inventing additional audio.
			QByteArray output;
			const qint16 sample = floatToSample(m_sampleBuffer.constLast());
			appendLittle16(output, static_cast<quint16>(sample));
			if (m_file && m_file->write(output) == output.size())
			{
				m_writtenBytes += static_cast<quint64>(output.size());
			}
		}
		finalize(true, QString());
	}

	void AudioRecorder::setPaused(bool paused)
	{
		if (!m_source || !m_recording || m_paused == paused)
		{
			return;
		}
		if (paused)
		{
			m_source->suspend();
		}
		else
		{
			m_source->resume();
		}
		m_paused = paused;
		emit pausedChanged(m_paused);
	}

	bool AudioRecorder::isRecording() const
	{
		return m_recording;
	}

	bool AudioRecorder::isPaused() const
	{
		return m_paused;
	}

	QString AudioRecorder::destination() const
	{
		return m_destination;
	}

	void AudioRecorder::onReadyRead()
	{
		if (!m_io || !m_recording)
		{
			return;
		}
		const QByteArray chunk = m_io->readAll();
		if (!chunk.isEmpty())
		{
			appendConverted(chunk);
		}
	}

	void AudioRecorder::appendConverted(const QByteArray& input)
	{
		const int bytesPerSample = [](QAudioFormat::SampleFormat format)
		{
			switch (format)
			{
			case QAudioFormat::UInt8:
				return 1;
			case QAudioFormat::Int16:
				return 2;
			case QAudioFormat::Int32:
			case QAudioFormat::Float:
				return 4;
			default:
				return 0;
			}
		}(m_inputFormat.sampleFormat());
		if (bytesPerSample == 0 || m_inputChannels <= 0)
		{
			return;
		}
		const int frameBytes = bytesPerSample * m_inputChannels;
		const int frames = input.size() / frameBytes;
		if (frames <= 0)
		{
			return;
		}
		m_sampleBuffer.reserve(m_sampleBuffer.size() + frames);
		const char* data = input.constData();
		for (int frame = 0; frame < frames; ++frame)
		{
			float sum = 0.0f;
			for (int channel = 0; channel < m_inputChannels; ++channel)
			{
				const char* sample = data + frame * frameBytes + channel * bytesPerSample;
				switch (m_inputFormat.sampleFormat())
				{
				case QAudioFormat::UInt8:
					sum += (static_cast<quint8>(*sample) - 128.0f) / 128.0f;
					break;
				case QAudioFormat::Int16:
					sum += static_cast<float>(qFromLittleEndian<qint16>(sample)) / 32768.0f;
					break;
				case QAudioFormat::Int32:
					sum += static_cast<float>(qFromLittleEndian<qint32>(sample)) /
						static_cast<float>(2147483648.0);
					break;
				case QAudioFormat::Float:
				{
					float value = 0.0f;
					memcpy(&value, sample, sizeof(float));
					sum += value;
					break;
				}
				default:
					break;
				}
			}
			m_sampleBuffer.append(sum / static_cast<float>(m_inputChannels));
		}
		QByteArray output;
		qreal peak = 0.0;
		while (m_resampleCursor + 1.0 < m_sampleBuffer.size())
		{
			const int index = static_cast<int>(m_resampleCursor);
			const double fraction = m_resampleCursor - index;
			const float sample = static_cast<float>(
				m_sampleBuffer.at(index) * (1.0 - fraction) +
				m_sampleBuffer.at(index + 1) * fraction
			);
			const float magnitude = std::fabs(sample);
			if (magnitude > peak)
			{
				peak = magnitude;
			}
			appendLittle16(output, static_cast<quint16>(floatToSample(sample)));
			m_resampleCursor += m_inputStep;
		}
		const int discard = static_cast<int>(m_resampleCursor);
		if (discard > 0)
		{
			m_sampleBuffer.remove(0, discard);
			m_resampleCursor -= discard;
		}
		if (!output.isEmpty() && m_file)
		{
			if (m_file->write(output) == output.size())
			{
				m_writtenBytes += static_cast<quint64>(output.size());
			}
			else
			{
				m_error = QStringLiteral("Audio write failed: ") + m_file->errorString();
				finalize(false, m_error);
				return;
			}
		}
		const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
		if (nowMs - m_lastLevelMs >= 50)
		{
			m_lastLevelMs = nowMs;
			m_level = qBound<qreal>(0.0, peak, 1.0);
			emit levelChanged(m_level);
		}
	}

	void AudioRecorder::onAudioStateChanged(QAudio::State state)
	{
		if (!m_recording || m_stopping)
		{
			return;
		}
		if (state == QAudio::StoppedState && m_source && m_source->error() != QAudio::NoError)
		{
			const QAudio::Error audioError = m_source->error();
			finalize(false, audioErrorText(audioError));
		}
	}

	void AudioRecorder::onAudioInputsChanged()
	{
		if (!m_recording || m_stopping)
		{
			return;
		}
		for (const QAudioDevice& device : QMediaDevices::audioInputs())
		{
			if (QString::fromUtf8(device.id()) == m_selectedDeviceId)
			{
				return;
			}
		}
		finalize(false, QStringLiteral("Microphone device is no longer available"));
	}

	void AudioRecorder::onMaxDurationReached()
	{
		if (m_recording)
		{
			stop();
		}
	}
} // namespace deck
