#include "renderer.h"
#include "window.h"

#include <d3d12.h>
#include <dxgi1_6.h>

namespace Renderer
{
	IDXGIFactory7* factory = nullptr;
	IDXGIAdapter4* adapter = nullptr;
	IDXGISwapChain4* swapChain = nullptr;
	ID3D12Device10* device = nullptr;

	ID3D12CommandQueue* commandQueue = nullptr;
	ID3D12CommandAllocator* commandAllocator = nullptr;
	ID3D12GraphicsCommandList* commandList = nullptr;

	unsigned int rtvDescriptorSize;
	unsigned int frameIndex;
	constexpr unsigned int outputBufferCount = 2;
	constexpr float clearColor[] = { 1.f, 0.5f, 0.2f, 0.f };

	unsigned int swapchainWidth;
	unsigned int swapchainHeight;

	ID3D12DescriptorHeap* rtvHeap = nullptr;
	ID3D12Resource* outputTargets[outputBufferCount] = { nullptr, nullptr };
	D3D12_VIEWPORT outputViewport;
	D3D12_RECT outputScissorRect;

	HANDLE fenceEvent;
	ID3D12Fence1* fence = nullptr;
	unsigned __int64 fenceValue;

	void createDevice();
	void createCommandList();
	void createSwapChain();
	void createRenderTargetView();
	void createFence();
	void wait();
}

void Renderer::init()
{
	createDevice();
	createCommandList();
	createSwapChain();
	createRenderTargetView();
	createFence();
}

void Renderer::update()
{
	if (!commandAllocator) { return; }

	HANDLE frameLatencyWaitableObject = swapChain->GetFrameLatencyWaitableObject();
	WaitForSingleObject(frameLatencyWaitableObject, INFINITE);

	commandAllocator->Reset();
	commandList->Reset(commandAllocator, nullptr);
	commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	D3D12_RESOURCE_BARRIER resourceBarrier;
	resourceBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	resourceBarrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	resourceBarrier.Transition.pResource = outputTargets[frameIndex];
	resourceBarrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
	resourceBarrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
	resourceBarrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
	commandList->ResourceBarrier(1, &resourceBarrier);

	D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = rtvHeap->GetCPUDescriptorHandleForHeapStart();
	rtvHandle.ptr += frameIndex * rtvDescriptorSize;

	commandList->OMSetRenderTargets(1, &rtvHandle, FALSE, nullptr);
	commandList->ClearRenderTargetView(rtvHandle, clearColor, 0, nullptr);

	commandList->RSSetViewports(1, &outputViewport);
	commandList->RSSetScissorRects(1, &outputScissorRect);

	resourceBarrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
	resourceBarrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	commandList->ResourceBarrier(1, &resourceBarrier);

	commandList->Close();
	commandQueue->ExecuteCommandLists(1, reinterpret_cast<ID3D12CommandList**>(&commandList));
	swapChain->Present(1, 0);

	wait();
}

void Renderer::cleanUp()
{
	for (size_t i = 0; i < outputBufferCount; i++)
	{
		outputTargets[i]->Release();
	}
	rtvHeap->Release();

	commandList->Release();
	commandAllocator->Release();
	commandQueue->Release();

	swapChain->Release();
	device->Release();
	adapter->Release();
	factory->Release();
}

void Renderer::resize(unsigned int width, unsigned int height)
{
	if ((width == 0) || (height == 0)) { return; }
	if ((width == swapchainWidth) && (height == swapchainHeight)) { return; }
	if (!swapChain) { return; }

	swapchainWidth = width;
	swapchainHeight = height;

	for (unsigned int i = 0; i < outputBufferCount; i++)
	{
		if (outputTargets[i])
		{
			outputTargets[i]->Release();
			outputTargets[i] = nullptr;
		}
	}

	swapChain->ResizeBuffers(outputBufferCount,
							 width,
							 height,
							 DXGI_FORMAT_R8G8B8A8_UNORM,
							 DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT);
	frameIndex = swapChain->GetCurrentBackBufferIndex();

	rtvDescriptorSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
	D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = rtvHeap->GetCPUDescriptorHandleForHeapStart();
	for (unsigned int i = 0; i < outputBufferCount; i++)
	{
		swapChain->GetBuffer(i, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&outputTargets[i]));
		device->CreateRenderTargetView(outputTargets[i], nullptr, rtvHandle);
		rtvHandle.ptr += rtvDescriptorSize;
	}

	outputViewport.TopLeftX = 0;
	outputViewport.TopLeftY = 0;
	outputViewport.Width = static_cast<float>(width);
	outputViewport.Height = static_cast<float>(height);

	outputScissorRect.left = 0;
	outputScissorRect.right = width;
	outputScissorRect.top = 0;
	outputScissorRect.bottom = height;
}

void Renderer::createDevice()
{
	unsigned int factoryFlags = 0;

	CreateDXGIFactory2(factoryFlags,
					   __uuidof(IDXGIFactory7),
					   reinterpret_cast<void**>(&factory));

	unsigned int adapterIndex = 0;
	while (factory->EnumAdapterByGpuPreference(adapterIndex++,
											   DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
											   __uuidof(IDXGIAdapter4),
											   reinterpret_cast<void**>(&adapter)) == S_OK)
	{
		DXGI_ADAPTER_DESC3 adapterDescription;
		adapter->GetDesc3(&adapterDescription);

		if (adapterDescription.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
		{
			adapter->Release();
			continue;
		}

		if (D3D12CreateDevice(adapter,
							  D3D_FEATURE_LEVEL_12_0,
							  _uuidof(ID3D12Device10),
							  reinterpret_cast<void**>(&device)) == S_OK) { break; }
		adapter->Release();
	}
}

void Renderer::createCommandList()
{
	D3D12_COMMAND_QUEUE_DESC commandQueueDescription;
	commandQueueDescription.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
	commandQueueDescription.Priority = D3D12_COMMAND_QUEUE_PRIORITY_HIGH;
	commandQueueDescription.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
	commandQueueDescription.NodeMask = 0;

	device->CreateCommandQueue(&commandQueueDescription,
							   __uuidof(ID3D12CommandQueue),
							   reinterpret_cast<void**>(&commandQueue));

	device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
								   __uuidof(ID3D12CommandAllocator),
								   reinterpret_cast<void**>(&commandAllocator));

	device->CreateCommandList(0,
							  D3D12_COMMAND_LIST_TYPE_DIRECT,
							  commandAllocator,
							  nullptr,
							  __uuidof(ID3D12GraphicsCommandList),
							  reinterpret_cast<void**>(&commandList));
}

void Renderer::createSwapChain()
{
	swapchainWidth = Window::width;
	swapchainHeight = Window::height;

	DXGI_SWAP_CHAIN_DESC1 swapChainDescription;
	swapChainDescription.Width = swapchainWidth;
	swapChainDescription.Height = swapchainHeight;
	swapChainDescription.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	swapChainDescription.Stereo = FALSE;
	swapChainDescription.SampleDesc.Count = 1;
	swapChainDescription.SampleDesc.Quality = 0;
	swapChainDescription.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapChainDescription.BufferCount = outputBufferCount;
	swapChainDescription.Scaling = DXGI_SCALING_STRETCH;
	swapChainDescription.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
	swapChainDescription.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
	swapChainDescription.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;

	factory->CreateSwapChainForHwnd(commandQueue,
									Window::handle,
									&swapChainDescription,
									nullptr,
									nullptr,
									reinterpret_cast<IDXGISwapChain1**>(&swapChain));
	factory->MakeWindowAssociation(Window::handle, DXGI_MWA_NO_ALT_ENTER);
	frameIndex = swapChain->GetCurrentBackBufferIndex();
	swapChain->SetMaximumFrameLatency(1);

	outputViewport.TopLeftX = 0;
	outputViewport.TopLeftY = 0;
	outputViewport.Width = static_cast<float>(swapchainWidth);
	outputViewport.Height = static_cast<float>(swapchainHeight);
	outputViewport.MinDepth = D3D12_MIN_DEPTH;
	outputViewport.MaxDepth = D3D12_MAX_DEPTH;

	outputScissorRect.left = 0;
	outputScissorRect.top = 0;
	outputScissorRect.right = swapchainWidth;
	outputScissorRect.bottom = swapchainHeight;
}

void Renderer::createRenderTargetView()
{
	D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDescription;
	rtvHeapDescription.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
	rtvHeapDescription.NumDescriptors = outputBufferCount + 2;
	rtvHeapDescription.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
	rtvHeapDescription.NodeMask = 0;
	device->CreateDescriptorHeap(&rtvHeapDescription,
								 __uuidof(ID3D12DescriptorHeap),
								 reinterpret_cast<void**>(&rtvHeap));

	rtvDescriptorSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
	D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = rtvHeap->GetCPUDescriptorHandleForHeapStart();
	for (unsigned int i = 0; i < outputBufferCount; i++)
	{
		swapChain->GetBuffer(i, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&outputTargets[i]));
		device->CreateRenderTargetView(outputTargets[i], nullptr, rtvHandle);
		rtvHandle.ptr += rtvDescriptorSize;
	}
}

void Renderer::createFence()
{
	device->CreateFence(0,
						D3D12_FENCE_FLAG_NONE,
						__uuidof(ID3D12Fence1),
						reinterpret_cast<void**>(&fence));
	fenceValue = 1;
	fenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
}

void Renderer::wait()
{
	unsigned __int64 previousFenceValue = fenceValue;
	commandQueue->Signal(fence, previousFenceValue);
	fenceValue++;

	if (fence->GetCompletedValue() < previousFenceValue)
	{
		fence->SetEventOnCompletion(previousFenceValue, fenceEvent);
		WaitForSingleObject(fenceEvent, INFINITE);
	}

	frameIndex = swapChain->GetCurrentBackBufferIndex();
}