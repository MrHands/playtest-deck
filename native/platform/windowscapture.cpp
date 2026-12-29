#include <QTimer>
#include <d3d11.h>
#include <dxgi.h>
#include <memory>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>

#include "windowscapture.hpp"

using namespace winrt::Windows::Graphics;
using namespace winrt::Windows::Graphics::Capture;

namespace
{
	qint64 systemTimeUs()
	{
		LARGE_INTEGER counter{};
		LARGE_INTEGER frequency{};
		winrt::check_bool(QueryPerformanceCounter(&counter));
		winrt::check_bool(QueryPerformanceFrequency(&frequency));
		return counter.QuadPart / frequency.QuadPart * 1000000 +
			counter.QuadPart % frequency.QuadPart * 1000000 / frequency.QuadPart;
	}
} // namespace

// All COM objects, GPU waits and image readback belong to this worker's thread.
class WindowsCapture::Private : public QObject
{
public:
	explicit Private(WindowsCapture* owner) : m_owner(owner)
	{
		m_timer = new QTimer(this);
		m_timer->setInterval(16);
		connect(
			m_timer,
			&QTimer::timeout,
			this,
			[this]
			{
				poll();
			}
		);
	}

	~Private() override
	{
		stop();
		if (m_apartment)
		{
			winrt::uninit_apartment();
		}
	}

	void start(quintptr id, bool display, quint64 generation)
	{
		stop();
		m_generation = generation;
		m_id = id;
		m_display = display;
		try
		{
			if (!m_apartment)
			{
				winrt::init_apartment(winrt::apartment_type::multi_threaded);
				m_apartment = true;
			}
			if (!GraphicsCaptureSession::IsSupported())
			{
				fail(QStringLiteral("Windows Graphics Capture is unavailable or disabled by policy."
				));
				return;
			}
			auto interop =
				winrt::get_activation_factory<GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
			if (display)
			{
				MONITORINFO info{};
				info.cbSize = sizeof(info);
				if (!GetMonitorInfoW(reinterpret_cast<HMONITOR>(id), &info))
				{
					fail(QStringLiteral("Display was removed. Reselect the source."));
					return;
				}
				winrt::check_hresult(interop->CreateForMonitor(
					reinterpret_cast<HMONITOR>(id),
					winrt::guid_of<GraphicsCaptureItem>(),
					winrt::put_abi(m_item)
				));
			}
			else
			{
				if (!IsWindow(reinterpret_cast<HWND>(id)) || IsIconic(reinterpret_cast<HWND>(id)))
				{
					fail(QStringLiteral("Window was closed or minimized. Reselect a visible source."
					));
					return;
				}
				winrt::check_hresult(interop->CreateForWindow(
					reinterpret_cast<HWND>(id),
					winrt::guid_of<GraphicsCaptureItem>(),
					winrt::put_abi(m_item)
				));
			}
			m_size = m_item.Size();
			if (m_size.Width <= 0 || m_size.Height <= 0)
			{
				fail(QStringLiteral("Capture source geometry is unknown."));
				return;
			}
			winrt::check_hresult(D3D11CreateDevice(
				nullptr,
				D3D_DRIVER_TYPE_HARDWARE,
				nullptr,
				D3D11_CREATE_DEVICE_BGRA_SUPPORT,
				nullptr,
				0,
				D3D11_SDK_VERSION,
				m_device.put(),
				nullptr,
				m_context.put()
			));
			auto dxgi = m_device.as<IDXGIDevice>();
			winrt::com_ptr<IInspectable> inspectable;
			winrt::check_hresult(CreateDirect3D11DeviceFromDXGIDevice(dxgi.get(), inspectable.put())
			);
			m_interopDevice = winrt::Windows::Graphics::DirectX::Direct3D11::IDirect3DDevice{
				inspectable.detach(), winrt::take_ownership_from_abi
			};
			m_pool = Direct3D11CaptureFramePool::CreateFreeThreaded(
				m_interopDevice,
				winrt::Windows::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,
				2,
				m_size
			);
			m_closed = std::make_shared<std::atomic_bool>(false);
			m_closedRevoker = m_item.Closed(
				winrt::auto_revoke,
				[weak = std::weak_ptr<std::atomic_bool>(m_closed)](const auto&, const auto&)
				{
					if (auto state = weak.lock())
					{
						state->store(true);
					}
				}
			);
			m_session = m_pool.CreateCaptureSession(m_item);
			// Do not disable the system sharing border or request borderless authorization.
			m_session.StartCapture();
			m_timer->start();
		}
		catch (const winrt::hresult_error& error)
		{
			fail(QString::fromWCharArray(error.message().c_str()));
		}
	}

	void stop()
	{
		m_timer->stop();
		m_closedRevoker.revoke();
		m_closed.reset();
		try
		{
			if (m_session)
			{
				m_session.Close();
			}
			if (m_pool)
			{
				m_pool.Close();
			}
		}
		catch (const winrt::hresult_error&)
		{
			// Authorization may already have been revoked; release our remaining references.
		}
		m_session = nullptr;
		m_deferredFrame = nullptr;
		m_pool = nullptr;
		m_item = nullptr;
		m_interopDevice = nullptr;
		m_staging = nullptr;
		m_context = nullptr;
		m_device = nullptr;
		m_deliveryPending = false;
		m_lastSourceUs = -1;
	}

private:
	void fail(const QString& message)
	{
		stop();
		const auto generation = m_generation;
		QMetaObject::invokeMethod(
			m_owner,
			[owner = m_owner, generation, message]
			{
				if (owner->m_generation.load() == generation)
				{
					emit owner->failed(message);
				}
			},
			Qt::QueuedConnection
		);
	}

	void poll()
	{
		try
		{
			if (!m_pool)
			{
				return;
			}
			MONITORINFO info{};
			info.cbSize = sizeof(info);
			if ((m_closed && m_closed->load()) ||
				(m_display && !GetMonitorInfoW(reinterpret_cast<HMONITOR>(m_id), &info)) ||
				(!m_display &&
				 (!IsWindow(reinterpret_cast<HWND>(m_id)) || IsIconic(reinterpret_cast<HWND>(m_id)))
				))
			{
				fail(QStringLiteral("Capture source closed, minimized or was revoked. Reselect it.")
				);
				return;
			}
			if (m_deliveryPending)
			{
				return;
			}
			Direct3D11CaptureFrame frame = std::move(m_deferredFrame);
			const bool hadDeferredFrame = bool(frame);
			// Drain the bounded two-frame pool; read back only the newest available frame.
			for (int i = 0; !hadDeferredFrame && i < 2; ++i)
			{
				auto next = m_pool.TryGetNextFrame();
				if (!next)
				{
					break;
				}
				if (frame)
				{
					frame.Close();
				}
				frame = std::move(next);
			}
			if (!frame)
			{
				return;
			}
			const auto size = frame.ContentSize();
			if (size.Width != m_size.Width || size.Height != m_size.Height)
			{
				fail(QStringLiteral("Source size changed. Reselect bounds; no wider image is used.")
				);
				return;
			}
			const qint64 sourceUs = frame.SystemRelativeTime().count() / 10;
			const auto ageUs = systemTimeUs() - sourceUs;
			if (ageUs < 0 && ageUs >= -50000)
			{
				// WGC may timestamp the next presentation. Wait until that QPC instant, never
				// report a negative frame age as fresh evidence. Retain at most one such frame.
				m_deferredFrame = std::move(frame);
				return;
			}
			if (ageUs < 0 || ageUs > 250000 || sourceUs <= m_lastSourceUs)
			{
				fail(QStringLiteral("Stale or non-increasing WGC frame rejected (sourceUs=%1, "
									"ageUs=%2, previousUs=%3).")
						 .arg(sourceUs)
						 .arg(ageUs)
						 .arg(m_lastSourceUs));
				return;
			}
			const auto surface =
				frame.Surface()
					.as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
			winrt::com_ptr<ID3D11Texture2D> texture;
			winrt::check_hresult(
				surface->GetInterface(__uuidof(ID3D11Texture2D), texture.put_void())
			);
			D3D11_TEXTURE2D_DESC desc{};
			texture->GetDesc(&desc);
			if (desc.Width != UINT(m_size.Width) || desc.Height != UINT(m_size.Height))
			{
				fail(QStringLiteral("WGC surface geometry differs from the selected source."));
				return;
			}
			if (!m_staging)
			{
				desc.Usage = D3D11_USAGE_STAGING;
				desc.BindFlags = 0;
				desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
				desc.MiscFlags = 0;
				winrt::check_hresult(m_device->CreateTexture2D(&desc, nullptr, m_staging.put()));
			}
			m_context->CopyResource(m_staging.get(), texture.get());
			D3D11_MAPPED_SUBRESOURCE mapped{};
			winrt::check_hresult(m_context->Map(m_staging.get(), 0, D3D11_MAP_READ, 0, &mapped));
			QImage image = QImage(
							   static_cast<const uchar*>(mapped.pData),
							   m_size.Width,
							   m_size.Height,
							   qsizetype(mapped.RowPitch),
							   QImage::Format_ARGB32
			)
							   .copy();
			m_context->Unmap(m_staging.get(), 0);
			frame.Close();
			if (image.isNull() || systemTimeUs() - sourceUs > 250000)
			{
				fail(QStringLiteral("Readback failed or source frame became stale."));
				return;
			}
			m_lastSourceUs = sourceUs;
			m_deliveryPending = true;
			const auto generation = m_generation;
			QMetaObject::invokeMethod(
				m_owner,
				[this, owner = m_owner, generation, image, sourceUs]
				{
					if (owner->m_generation.load() == generation)
					{
						emit owner->frameReady(image, sourceUs);
					}
					QMetaObject::invokeMethod(
						this,
						[this, generation]
						{
							if (m_generation == generation)
							{
								m_deliveryPending = false;
							}
						},
						Qt::QueuedConnection
					);
				},
				Qt::QueuedConnection
			);
		}
		catch (const winrt::hresult_error& error)
		{
			fail(QString::fromWCharArray(error.message().c_str()));
		}
	}

	WindowsCapture* m_owner;
	QTimer* m_timer;
	bool m_apartment = false;
	bool m_display = false;
	bool m_deliveryPending = false;
	quintptr m_id = 0;
	quint64 m_generation = 0;
	qint64 m_lastSourceUs = -1;
	SizeInt32 m_size{};
	GraphicsCaptureItem m_item{nullptr};
	Direct3D11CaptureFramePool m_pool{nullptr};
	Direct3D11CaptureFrame m_deferredFrame{nullptr};
	GraphicsCaptureSession m_session{nullptr};
	GraphicsCaptureItem::Closed_revoker m_closedRevoker;
	std::shared_ptr<std::atomic_bool> m_closed;
	winrt::com_ptr<ID3D11Device> m_device;
	winrt::com_ptr<ID3D11DeviceContext> m_context;
	winrt::com_ptr<ID3D11Texture2D> m_staging;
	winrt::Windows::Graphics::DirectX::Direct3D11::IDirect3DDevice m_interopDevice{nullptr};
};

WindowsCapture::WindowsCapture(QObject* parent) : QObject(parent), m_worker(new Private(this))
{
	m_worker->moveToThread(&m_thread);
	connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
	m_thread.start();
}

WindowsCapture::~WindowsCapture()
{
	++m_generation;
	QMetaObject::invokeMethod(
		m_worker,
		[this]
		{
			m_worker->stop();
		},
		Qt::BlockingQueuedConnection
	);
	m_thread.quit();
	m_thread.wait();
}

bool WindowsCapture::startWindow(quintptr nativeWindow)
{
	const auto generation = ++m_generation;
	QMetaObject::invokeMethod(
		m_worker,
		[this, nativeWindow, generation]
		{
			m_worker->start(nativeWindow, false, generation);
		},
		Qt::QueuedConnection
	);
	return true;
}

bool WindowsCapture::startDisplay(quintptr nativeMonitor)
{
	const auto generation = ++m_generation;
	QMetaObject::invokeMethod(
		m_worker,
		[this, nativeMonitor, generation]
		{
			m_worker->start(nativeMonitor, true, generation);
		},
		Qt::QueuedConnection
	);
	return true;
}

void WindowsCapture::stop()
{
	++m_generation;
	QMetaObject::invokeMethod(
		m_worker,
		[this]
		{
			m_worker->stop();
		},
		Qt::QueuedConnection
	);
}
