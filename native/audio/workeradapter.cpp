#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QProcess>
#include <QTimer>
#include <QUuid>

#include "speechruntime.hpp"
#include "workeradapter.hpp"

namespace deck
{
	namespace
	{
		constexpr int c_maxLineBytes = 64 * 1024;
		constexpr int c_maxStderrBytes = 4096;
	} // namespace

	WorkerAdapter::WorkerAdapter(QObject* parent) : QObject(parent)
	{
		m_timeout = new QTimer(this);
		m_timeout->setSingleShot(true);
		connect(
			m_timeout,
			&QTimer::timeout,
			this,
			[this]
			{
				if (m_callback)
				{
					finishRequest(
						TranscriptResult{}, QStringLiteral("Transcription timed out"), true
					);
				}
			}
		);
	}

	WorkerAdapter::~WorkerAdapter()
	{
		close();
	}

	QString WorkerAdapter::resolveScriptPath(
		const QString& applicationDirectory, const QString& workingDirectory
	)
	{
		SpeechRuntimeOptions options;
		options.m_applicationDirectory = applicationDirectory;
		options.m_workingDirectory = workingDirectory;
		const SpeechRuntime runtime = SpeechRuntimeResolver::resolve(options);
		if (!runtime.m_script.isEmpty())
		{
			return runtime.m_script;
		}
		return QString();
	}

	QStringList WorkerAdapter::workerArguments(
		const WorkerOptions& options,
		const QString& mode,
		const QString& fixturePath,
		const QString& expectedText
	)
	{
		QStringList arguments;
		arguments << QStringLiteral("-u") << options.m_scriptPath;
		if (!mode.isEmpty())
		{
			arguments << QStringLiteral("--mode") << mode;
		}
		arguments << QStringLiteral("--model") << options.m_model << QStringLiteral("--device")
				  << options.m_device << QStringLiteral("--compute-type") << options.m_computeType
				  << QStringLiteral("--cpu-threads") << QString::number(options.m_cpuThreads)
				  << QStringLiteral("--language") << options.m_language;
		if (!fixturePath.isEmpty())
		{
			arguments << QStringLiteral("--fixture") << fixturePath;
		}
		if (!expectedText.isEmpty())
		{
			arguments << QStringLiteral("--expected") << expectedText;
		}
		return arguments;
	}

	QStringList WorkerAdapter::runtimeArguments(
		const WorkerOptions& options, const QString& mode, const QString& fixturePath
	)
	{
		QStringList arguments;
		arguments << QStringLiteral("-u") << options.m_scriptPath << QStringLiteral("--mode")
				  << mode;
		if (!fixturePath.isEmpty())
		{
			arguments << QStringLiteral("--fixture") << fixturePath;
		}
		return arguments;
	}

	void WorkerAdapter::setOptions(const WorkerOptions& options)
	{
		m_options = options;
	}

	const WorkerOptions& WorkerAdapter::options() const
	{
		return m_options;
	}

	bool WorkerAdapter::isBusy() const
	{
		return static_cast<bool>(m_callback);
	}

	bool WorkerAdapter::isProcessRunning() const
	{
		return m_process && m_process->state() != QProcess::NotRunning;
	}

	QStringList WorkerAdapter::arguments() const
	{
		return workerArguments(m_options);
	}

	void WorkerAdapter::ensureProcess()
	{
		if (isProcessRunning())
		{
			return;
		}
		discardProcess();
		m_process = new QProcess(this);
		m_process->setProcessChannelMode(QProcess::SeparateChannels);
		connect(
			m_process, &QProcess::readyReadStandardOutput, this, &WorkerAdapter::onStandardOutput
		);
		connect(
			m_process,
			&QProcess::readyReadStandardError,
			this,
			[this]
			{
				if (!m_process)
				{
					return;
				}
				m_stderrTail.append(m_process->readAllStandardError());
				if (m_stderrTail.size() > c_maxStderrBytes)
				{
					m_stderrTail = m_stderrTail.right(c_maxStderrBytes);
				}
			}
		);
		connect(
			m_process,
			&QProcess::errorOccurred,
			this,
			[this](QProcess::ProcessError error)
			{
				if (!m_process || error != QProcess::FailedToStart)
				{
					return;
				}
				const QString message = QStringLiteral("Transcription worker failed to start: ") +
					m_process->errorString();
				if (m_callback)
				{
					finishRequest(TranscriptResult{}, message, false);
				}
				else
				{
					emit workerError(message);
				}
				discardProcess();
			}
		);
		connect(
			m_process,
			qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
			this,
			[this](int exitCode, QProcess::ExitStatus)
			{
				const QString stderrText = QString::fromUtf8(m_stderrTail).trimmed();
				const QString message =
					QStringLiteral("Whisper worker exited (%1)%2")
						.arg(exitCode)
						.arg(stderrText.isEmpty() ? QString() : QStringLiteral(": ") + stderrText);
				if (m_callback)
				{
					finishRequest(TranscriptResult{}, message, false);
				}
				else
				{
					emit workerError(message);
				}
				discardProcess();
			}
		);
		connect(m_process, &QProcess::started, this, &WorkerAdapter::flushPendingRequest);
		m_stdoutBuffer.clear();
		m_stderrTail.clear();
		m_process->start(m_options.m_python, arguments());
	}

	void WorkerAdapter::flushPendingRequest()
	{
		if (!m_process || m_pendingRequestLine.isEmpty() || !m_callback)
		{
			return;
		}
		const QByteArray line = m_pendingRequestLine;
		m_pendingRequestLine.clear();
		if (m_process->write(line) != line.size())
		{
			finishRequest(
				TranscriptResult{}, QStringLiteral("Could not send transcription request"), true
			);
			return;
		}
		m_timeout->start(qMax(1, m_options.m_timeoutMs));
	}

	void WorkerAdapter::transcribe(
		const QString& requestId,
		const QString& audioPath,
		const QString& prompt,
		std::function<void(const TranscriptResult&, const QString& error)> callback
	)
	{
		if (m_callback)
		{
			if (callback)
			{
				callback(TranscriptResult{}, QStringLiteral("Transcription worker is busy"));
			}
			return;
		}
		if (m_options.m_python.isEmpty() || m_options.m_scriptPath.isEmpty() ||
			m_options.m_model.isEmpty())
		{
			if (callback)
			{
				callback(
					TranscriptResult{},
					m_options.m_model.isEmpty()
						? QStringLiteral("No local transcription model is available")
						: QStringLiteral("Transcription worker is not configured")
				);
			}
			return;
		}
		m_requestId =
			requestId.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : requestId;
		m_callback = std::move(callback);
		ensureProcess();
		if (!m_process)
		{
			return;
		}
		QJsonObject request;
		request.insert(QStringLiteral("id"), m_requestId);
		request.insert(QStringLiteral("audio"), audioPath);
		if (!prompt.isEmpty())
		{
			request.insert(QStringLiteral("prompt"), prompt);
		}
		m_pendingRequestLine = QJsonDocument(request).toJson(QJsonDocument::Compact) + '\n';
		if (m_process->state() == QProcess::Running)
		{
			flushPendingRequest();
		}
	}

	void WorkerAdapter::onStandardOutput()
	{
		if (!m_process)
		{
			return;
		}
		m_stdoutBuffer.append(m_process->readAllStandardOutput());
		while (m_stdoutBuffer.contains('\n'))
		{
			const int newline = m_stdoutBuffer.indexOf('\n');
			QByteArray line = m_stdoutBuffer.left(newline);
			m_stdoutBuffer.remove(0, newline + 1);
			if (line.endsWith('\r'))
			{
				line.chop(1);
			}
			processLine(line);
			if (!m_callback)
			{
				break;
			}
		}
		if (m_stdoutBuffer.size() > c_maxLineBytes && !m_stdoutBuffer.contains('\n'))
		{
			m_stdoutBuffer.clear();
			finishRequest(
				TranscriptResult{},
				QStringLiteral("Transcription worker response exceeded the line limit"),
				true
			);
		}
	}

	void WorkerAdapter::processLine(const QByteArray& line)
	{
		QJsonParseError parseError;
		const QJsonDocument document = QJsonDocument::fromJson(line, &parseError);
		if (parseError.error != QJsonParseError::NoError || !document.isObject())
		{
			emit workerError(QStringLiteral("Malformed transcription worker output"));
			return;
		}
		const QJsonObject response = document.object();
		if (!m_callback || response.value(QLatin1String("id")).toString() != m_requestId)
		{
			return;
		}
		if (response.contains(QLatin1String("error")))
		{
			finishRequest(
				TranscriptResult{},
				response.value(QLatin1String("error"))
					.toString(QStringLiteral("Transcription failed")),
				false
			);
			return;
		}
		if (!response.value(QLatin1String("text")).isString() ||
			!response.value(QLatin1String("segments")).isArray())
		{
			finishRequest(
				TranscriptResult{}, QStringLiteral("Invalid transcription response"), false
			);
			return;
		}
		TranscriptResult result;
		result.m_text = response.value(QLatin1String("text")).toString();
		result.m_language = response.value(QLatin1String("language")).toString();
		for (const auto& item : response.value(QLatin1String("segments")).toArray())
		{
			const QJsonObject segmentObject = item.toObject();
			if (!item.isObject() || !segmentObject.value(QLatin1String("text")).isString())
			{
				finishRequest(
					TranscriptResult{}, QStringLiteral("Invalid transcription response"), false
				);
				return;
			}
			TranscriptionSegment segment;
			segment.m_start = segmentObject.value(QLatin1String("start")).toDouble();
			segment.m_end = segmentObject.value(QLatin1String("end")).toDouble();
			segment.m_text = segmentObject.value(QLatin1String("text")).toString();
			result.m_segments.append(segment);
		}
		finishRequest(result, QString(), false);
	}

	void WorkerAdapter::finishRequest(
		const TranscriptResult& result, const QString& error, bool killProcess
	)
	{
		auto callback = std::move(m_callback);
		m_callback = nullptr;
		m_timeout->stop();
		m_stdoutBuffer.clear();
		m_requestId.clear();
		if (killProcess)
		{
			discardProcess();
		}
		if (callback)
		{
			callback(result, error);
		}
	}

	void WorkerAdapter::discardProcess()
	{
		if (!m_process)
		{
			return;
		}
		m_process->disconnect(this);
		if (m_process->state() != QProcess::NotRunning)
		{
			m_process->kill();
			m_process->waitForFinished(500);
		}
		m_process->deleteLater();
		m_process = nullptr;
		m_stdoutBuffer.clear();
		m_stderrTail.clear();
		m_pendingRequestLine.clear();
	}

	void WorkerAdapter::cancel()
	{
		if (m_callback)
		{
			finishRequest(TranscriptResult{}, QStringLiteral("Transcription cancelled"), true);
		}
		else
		{
			discardProcess();
		}
	}

	void WorkerAdapter::close()
	{
		if (m_callback)
		{
			finishRequest(TranscriptResult{}, QStringLiteral("Transcription worker stopped"), true);
		}
		else
		{
			discardProcess();
		}
	}
} // namespace deck
