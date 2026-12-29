#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <d3d11.h>
#include <dxgi.h>
#include <memory>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>

class WindowsCapture;

// All COM objects, GPU waits and image readback belong to this worker's thread.
class WindowsCaptureWorker : public QObject
{
public:
	explicit WindowsCaptureWorker(WindowsCapture* owner);
	~WindowsCaptureWorker() override;

	void start(quintptr id, bool display, quint64 generation);
	void stop();

private:
	void fail(const QString& message);
	void poll();
	void recreatePool();

	WindowsCapture* m_owner;
	QTimer* m_timer;
	bool m_apartment = false;
	bool m_display = false;
	bool m_deliveryPending = false;
	quintptr m_id = 0;
	quint64 m_generation = 0;
	qint64 m_lastSourceUs = -1;
	winrt::Windows::Graphics::SizeInt32 m_size{};
	winrt::Windows::Graphics::Capture::GraphicsCaptureItem m_item{nullptr};
	winrt::Windows::Graphics::Capture::Direct3D11CaptureFramePool m_pool{nullptr};
	winrt::Windows::Graphics::Capture::Direct3D11CaptureFrame m_deferredFrame{nullptr};
	winrt::Windows::Graphics::Capture::GraphicsCaptureSession m_session{nullptr};
	winrt::Windows::Graphics::Capture::GraphicsCaptureItem::Closed_revoker m_closedRevoker;
	std::shared_ptr<std::atomic_bool> m_closed;
	winrt::com_ptr<ID3D11Device> m_device;
	winrt::com_ptr<ID3D11DeviceContext> m_context;
	winrt::com_ptr<ID3D11Texture2D> m_staging;
	winrt::Windows::Graphics::DirectX::Direct3D11::IDirect3DDevice m_interopDevice{nullptr};
};
