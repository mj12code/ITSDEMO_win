/* DirectX 12 window presenter for the entry run (on by default).

   The game writes mode 0x101 (640x480x8bpp) into the video window: selector
   0x0030 -> far_arena+0x420000 (GoProtected GDT entry 6). The DAC is the guest
   CurrPal (DS:A486, 6-bit bytes; FadePal clamps rises to 0x3F). This file
   uploads framebuffer+CurrPal to an RGBA texture and presents it in a window at
   the guest's own frame supply (the retrace seam). Enabled by default;
   ITSDEMO_PRESENT=0 keeps a headless run off D3D12 entirely.

   Adapted from develop/host/present.cpp (old phase, not built): fixed 640x480 source,
   CurrPal instead of a host-side palette, and WM_KEYDOWN feeds the guest key
   ring through HostInjectKey (VK -> the scan codes the real keyboard produces:
   Up C8 / Down D0 / Left CB / Right CD, Tab 0F, ESC 01, Space 39, Enter 1C). */

#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <d3dcompiler.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "runtime.h"

void HostInjectKey(uint16_t scan);  /* host_impl.cpp: push scan into KB ring */

namespace {

constexpr int kFbW = 640, kFbH = 480;
constexpr uint32_t kFbBase = 0x420000;  /* video window (GoProtected) */
constexpr int kWindowW = 640, kWindowH = 480;
constexpr UINT kSwapBuffers = 3;

int g_enabled = -1;
int g_alive = 1;

struct Host {
    ID3D12Device *device = nullptr;
    ID3D12CommandQueue *queue = nullptr;
    IDXGISwapChain3 *swap = nullptr;
    ID3D12DescriptorHeap *rtv_heap = nullptr;
    ID3D12DescriptorHeap *srv_heap = nullptr;
    ID3D12Resource *targets[kSwapBuffers] = {};
    /* One texture / upload buffer / SRV / allocator / command list per swap slot.
       With a single set, every frame must wait for the previous frame's GPU work
       before reusing them; that per-frame fence is what kept the window at
       58.5 fps while the headless run renders 63.3 fps (run 7897). */
    ID3D12Resource *texture[kSwapBuffers] = {};
    ID3D12Resource *upload[kSwapBuffers] = {};
    uint8_t *upload_map[kSwapBuffers] = {};
    D3D12_CPU_DESCRIPTOR_HANDLE srv_cpu[kSwapBuffers] = {};
    D3D12_GPU_DESCRIPTOR_HANDLE srv_gpu[kSwapBuffers] = {};
    ID3D12CommandAllocator *allocator[kSwapBuffers] = {};
    ID3D12GraphicsCommandList *list[kSwapBuffers] = {};
    ID3D12RootSignature *root = nullptr;
    ID3D12PipelineState *pso = nullptr;
    ID3D12Fence *fence = nullptr;
    HANDLE fence_event = nullptr;
    UINT64 fence_value = 0;
    UINT64 fence_at[kSwapBuffers] = {};   /* fence value this slot must wait for */
    UINT rtv_stride = 0;
    UINT srv_stride = 0;
    UINT upload_pitch = 0;
    HWND hwnd = nullptr;
    double refresh_hz = 0.0;             /* panel rate the swap chain uses (DXGI/GDI) */
} h;

void Check(HRESULT hr, const char *what)
{
    if (FAILED(hr)) {
        std::fprintf(stderr, "present: %s failed: 0x%08lX\n", what, static_cast<unsigned long>(hr));
        g_alive = 0;  /* degrade to headless instead of killing the run */
        throw 0;      /* caught by Open()/Frame(); the run continues without a window */
    }
}

uint8_t VgaTo8(uint8_t dac)
{
    dac = static_cast<uint8_t>(dac & 0x3f);
    return static_cast<uint8_t>((dac << 2) | (dac >> 4));
}

void ExpandToUpload(UINT slot)
{
    /* The page the guest paints follows its GraphMode (320x200 for the 3D demo,
       640x480 for the logo/menus); nearest-neighbour it into the fixed texture. */
    const ScreenMode &m = VideoMode();
    const uint8_t *fb = far_arena + kFbBase;
    for (int y = 0; y < kFbH; y++) {
        uint8_t *row = h.upload_map[slot] + static_cast<size_t>(y) * h.upload_pitch;
        const uint8_t *src = fb + static_cast<size_t>(y * m.height / kFbH) * m.pitch;
        for (int x = 0; x < kFbW; x++) {
            const uint8_t *c = &g.CurrPal[src[x * m.width / kFbW] * 3];
            row[x * 4 + 0] = VgaTo8(c[0]);
            row[x * 4 + 1] = VgaTo8(c[1]);
            row[x * 4 + 2] = VgaTo8(c[2]);
            row[x * 4 + 3] = 255;
        }
    }
}

const char kShader[] = R"(
Texture2D tex0 : register(t0);
SamplerState samp0 : register(s0);
struct Out {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};
Out VSMain(uint id : SV_VertexID) {
    float2 uv = float2((id << 1) & 2, id & 2);
    Out o;
    o.uv = uv;
    /* w must be 1. w=0 fails -w<=x,y,z<=w, so the triangle is clipped away
       and the swapchain never shows far+0x420000. develop/host/present.cpp uses 1. */
    o.pos = float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
    return o;
}
float4 PSMain(Out i) : SV_Target {
    return tex0.Sample(samp0, i.uv);
}
)";

ID3DBlob *Compile(const char *entry, const char *profile)
{
    ID3DBlob *code = nullptr;
    ID3DBlob *errors = nullptr;
    Check(D3DCompile(kShader, sizeof(kShader) - 1, "present.hlsl", nullptr, nullptr,
                     entry, profile, D3DCOMPILE_OPTIMIZATION_LEVEL1, 0, &code, &errors),
          "D3DCompile");
    if (errors)
        errors->Release();
    return code;
}

void CreatePipeline()
{
    D3D12_DESCRIPTOR_RANGE range = {};
    range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    range.NumDescriptors = 1;
    range.BaseShaderRegister = 0;
    range.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    D3D12_ROOT_PARAMETER param = {};
    param.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    param.DescriptorTable.NumDescriptorRanges = 1;
    param.DescriptorTable.pDescriptorRanges = &range;
    param.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_STATIC_SAMPLER_DESC samp = {};
    samp.Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
    samp.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    samp.MaxLOD = D3D12_FLOAT32_MAX;

    D3D12_ROOT_SIGNATURE_DESC root_desc = {};
    root_desc.NumParameters = 1;
    root_desc.pParameters = &param;
    root_desc.NumStaticSamplers = 1;
    root_desc.pStaticSamplers = &samp;

    ID3DBlob *serialized = nullptr;
    ID3DBlob *errors = nullptr;
    Check(D3D12SerializeRootSignature(&root_desc, D3D_ROOT_SIGNATURE_VERSION_1, &serialized, &errors),
          "D3D12SerializeRootSignature");
    Check(h.device->CreateRootSignature(0, serialized->GetBufferPointer(), serialized->GetBufferSize(),
                                        IID_PPV_ARGS(&h.root)), "CreateRootSignature");
    serialized->Release();
    if (errors)
        errors->Release();

    ID3DBlob *vs = Compile("VSMain", "vs_5_0");
    ID3DBlob *ps = Compile("PSMain", "ps_5_0");

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso = {};
    pso.pRootSignature = h.root;
    pso.VS = { vs->GetBufferPointer(), vs->GetBufferSize() };
    pso.PS = { ps->GetBufferPointer(), ps->GetBufferSize() };
    pso.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pso.SampleMask = UINT_MAX;
    pso.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pso.RasterizerState.DepthClipEnable = TRUE;
    pso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso.NumRenderTargets = 1;
    pso.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    pso.SampleDesc.Count = 1;
    Check(h.device->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&h.pso)), "CreateGraphicsPipelineState");
    vs->Release();
    ps->Release();
}

/* Wait for the GPU work this slot last presented. Only that slot's resources are
   reused, so only that slot has to be idle; the previous code waited for the
   whole queue every frame. */
void WaitSlot(UINT slot)
{
    if (h.fence_at[slot] == 0 || h.fence->GetCompletedValue() >= h.fence_at[slot])
        return;
    Check(h.fence->SetEventOnCompletion(h.fence_at[slot], h.fence_event), "SetEventOnCompletion");
    WaitForSingleObject(h.fence_event, INFINITE);
}

/* The refresh rate the display the window sits on is actually running at. DXGI
   answers it precisely (millihertz), but FindClosestMatchingMode1/EnumOutputs can
   fail (no output attached to the default D3D adapter), so fall back to GDI, which
   reports the current mode of the monitor nearest the window. The presenter paces
   itself to this instead of to a guessed constant: producing faster than the
   display consumes wastes render time, and producing slower makes the display
   rescan the same page (the "same frame repeated" the user saw). */
void QueryRefresh()
{
    IDXGIDevice *dxgi_dev = nullptr;
    if (SUCCEEDED(h.device->QueryInterface(IID_PPV_ARGS(&dxgi_dev)))) {
        IDXGIAdapter *adapter = nullptr;
        if (SUCCEEDED(dxgi_dev->GetAdapter(&adapter))) {
            IDXGIOutput *output = nullptr;
            if (SUCCEEDED(adapter->EnumOutputs(0, &output))) {
                IDXGIOutput1 *out1 = nullptr;
                if (SUCCEEDED(output->QueryInterface(IID_PPV_ARGS(&out1)))) {
                    DXGI_MODE_DESC1 want = {};
                    want.Width = kWindowW;
                    want.Height = kWindowH;
                    want.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                    DXGI_MODE_DESC1 got = {};
                    const HRESULT hr = out1->FindClosestMatchingMode1(&want, &got, h.device);
                    if (SUCCEEDED(hr) && got.RefreshRate.Denominator != 0)
                        h.refresh_hz = static_cast<double>(got.RefreshRate.Numerator) /
                                       static_cast<double>(got.RefreshRate.Denominator);
                    else
                        std::fprintf(stderr, "present: FindClosestMatchingMode1: 0x%08lX\n",
                                     static_cast<unsigned long>(hr));
                    out1->Release();
                }
                output->Release();
            } else {
                std::fprintf(stderr, "present: EnumOutputs(0) failed (no output on the D3D adapter)\n");
            }
            adapter->Release();
        }
        dxgi_dev->Release();
    }
    if (h.refresh_hz <= 0.0 && h.hwnd != nullptr) {
        HMONITOR mon = MonitorFromWindow(h.hwnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFOEXW mi = {};
        mi.cbSize = sizeof mi;
        DEVMODEW dm = {};
        dm.dmSize = sizeof dm;
        if (mon != nullptr && GetMonitorInfoW(mon, &mi) &&
            EnumDisplaySettingsExW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm, 0) &&
            dm.dmDisplayFrequency > 0)
            h.refresh_hz = static_cast<double>(dm.dmDisplayFrequency);
    }
}

void CreateDeviceAndSwap()
{
    IDXGIFactory4 *factory = nullptr;
    Check(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)), "CreateDXGIFactory2");
    Check(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&h.device)), "D3D12CreateDevice");

    D3D12_COMMAND_QUEUE_DESC queue_desc = {};
    queue_desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    Check(h.device->CreateCommandQueue(&queue_desc, IID_PPV_ARGS(&h.queue)), "CreateCommandQueue");

    DXGI_SWAP_CHAIN_DESC1 sc = {};
    sc.Width = kWindowW;
    sc.Height = kWindowH;
    sc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sc.SampleDesc.Count = 1;
    sc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sc.BufferCount = kSwapBuffers;
    sc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    sc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    IDXGISwapChain1 *swap1 = nullptr;
    Check(factory->CreateSwapChainForHwnd(h.queue, h.hwnd, &sc, nullptr, nullptr, &swap1),
          "CreateSwapChainForHwnd");
    Check(swap1->QueryInterface(IID_PPV_ARGS(&h.swap)), "QueryInterface SwapChain3");
    swap1->Release();
    factory->Release();
    QueryRefresh();

    D3D12_DESCRIPTOR_HEAP_DESC rtv_desc = {};
    rtv_desc.NumDescriptors = kSwapBuffers;
    rtv_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    Check(h.device->CreateDescriptorHeap(&rtv_desc, IID_PPV_ARGS(&h.rtv_heap)), "RTV heap");
    h.rtv_stride = h.device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = h.rtv_heap->GetCPUDescriptorHandleForHeapStart();
    for (UINT i = 0; i < kSwapBuffers; i++) {
        Check(h.swap->GetBuffer(i, IID_PPV_ARGS(&h.targets[i])), "GetBuffer");
        h.device->CreateRenderTargetView(h.targets[i], nullptr, rtv);
        rtv.ptr += h.rtv_stride;
    }

    D3D12_DESCRIPTOR_HEAP_DESC srv_desc = {};
    srv_desc.NumDescriptors = kSwapBuffers;
    srv_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    srv_desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    Check(h.device->CreateDescriptorHeap(&srv_desc, IID_PPV_ARGS(&h.srv_heap)), "SRV heap");
    h.srv_stride = h.device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

    D3D12_HEAP_PROPERTIES default_heap = {};
    default_heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC tex = {};
    tex.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    tex.Width = kFbW;
    tex.Height = kFbH;
    tex.DepthOrArraySize = 1;
    tex.MipLevels = 1;
    tex.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    tex.SampleDesc.Count = 1;
    D3D12_SHADER_RESOURCE_VIEW_DESC srv = {};
    srv.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srv.Texture2D.MipLevels = 1;
    for (UINT i = 0; i < kSwapBuffers; i++) {
        Check(h.device->CreateCommittedResource(&default_heap, D3D12_HEAP_FLAG_NONE, &tex,
                                                D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr,
                                                IID_PPV_ARGS(&h.texture[i])), "texture");
        h.srv_cpu[i] = h.srv_heap->GetCPUDescriptorHandleForHeapStart();
        h.srv_cpu[i].ptr += static_cast<SIZE_T>(i) * h.srv_stride;
        h.srv_gpu[i] = h.srv_heap->GetGPUDescriptorHandleForHeapStart();
        h.srv_gpu[i].ptr += static_cast<SIZE_T>(i) * h.srv_stride;
        h.device->CreateShaderResourceView(h.texture[i], &srv, h.srv_cpu[i]);
    }

    h.upload_pitch = (kFbW * 4 + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1) &
                     ~(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1);
    D3D12_HEAP_PROPERTIES upload_heap = {};
    upload_heap.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC upload = {};
    upload.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    upload.Width = static_cast<UINT64>(h.upload_pitch) * kFbH;
    upload.Height = 1;
    upload.DepthOrArraySize = 1;
    upload.MipLevels = 1;
    upload.SampleDesc.Count = 1;  /* required even for BUFFER resources */
    upload.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    for (UINT i = 0; i < kSwapBuffers; i++) {
        Check(h.device->CreateCommittedResource(&upload_heap, D3D12_HEAP_FLAG_NONE, &upload,
                                                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                IID_PPV_ARGS(&h.upload[i])), "upload");
        Check(h.upload[i]->Map(0, nullptr, reinterpret_cast<void **>(&h.upload_map[i])), "Map upload");
    }

    for (UINT i = 0; i < kSwapBuffers; i++) {
        Check(h.device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                                               IID_PPV_ARGS(&h.allocator[i])), "allocator");
        Check(h.device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, h.allocator[i], nullptr,
                                          IID_PPV_ARGS(&h.list[i])), "command list");
        Check(h.list[i]->Close(), "initial Close");
    }
    Check(h.device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&h.fence)), "fence");
    h.fence_event = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    CreatePipeline();
}

void InjectVk(UINT vk, LPARAM lparam)
{
    /* The scan codes a real keyboard puts in the ring: Up C8 / Down D0 are the
       main-block extended pair, Left CB / Right CD the numeric-pad one.
       D1_Menu acts on Up C8, Down D0 and Tab 0F only, so Left and Right do
       nothing in the menu. The old map sent VK_DOWN -> CD and VK_LEFT -> CB
       (both ignored by the menu) and used VK_RIGHT -> D0 as a stand-in for
       Down, which is why driving the menu by hand needed the right arrow. */
    static const struct { UINT vk; uint16_t scan; } kMap[] = {
        { VK_UP, 0x00c8 },    { VK_DOWN, 0x00d0 }, { VK_LEFT, 0x00cb },  { VK_RIGHT, 0x00cd },
        { VK_TAB, 0x000f },   { VK_ESCAPE, 0x0001 }, { VK_SPACE, 0x0039 }, { VK_RETURN, 0x001c },
    };
    for (auto &m : kMap) {
        if (m.vk == vk) {
            HostInjectKey(m.scan);
            return;
        }
    }
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    if (msg == WM_KEYDOWN) {
        InjectVk(static_cast<UINT>(wparam), lparam);
        return 0;
    }
    if (msg == WM_CLOSE || msg == WM_DESTROY) {
        g_alive = 0;  /* stop presenting; the run continues headless */
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wparam, lparam);
}

int PumpMessages()
{
    MSG msg;
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            g_alive = 0;
            return 0;
        }
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return g_alive;
}

void PresentFrame()
{
    /* The back buffer index picks the slot: that slot's texture, upload buffer,
       SRV, allocator and command list are used for this frame only, so the frame
       waits for its own previous GPU work (usually long finished) instead of for
       the whole queue. */
    const UINT slot = h.swap->GetCurrentBackBufferIndex();
    WaitSlot(slot);
    ExpandToUpload(slot);

    Check(h.allocator[slot]->Reset(), "allocator Reset");
    Check(h.list[slot]->Reset(h.allocator[slot], h.pso), "list Reset");

    D3D12_RESOURCE_BARRIER to_copy = {};
    to_copy.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    to_copy.Transition.pResource = h.texture[slot];
    to_copy.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    to_copy.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
    to_copy.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    h.list[slot]->ResourceBarrier(1, &to_copy);

    D3D12_TEXTURE_COPY_LOCATION dst = {};
    dst.pResource = h.texture[slot];
    dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    D3D12_TEXTURE_COPY_LOCATION src = {};
    src.pResource = h.upload[slot];
    src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    src.PlacedFootprint.Footprint.Width = kFbW;
    src.PlacedFootprint.Footprint.Height = kFbH;
    src.PlacedFootprint.Footprint.Depth = 1;
    src.PlacedFootprint.Footprint.RowPitch = h.upload_pitch;
    h.list[slot]->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);

    D3D12_RESOURCE_BARRIER to_sample = to_copy;
    to_sample.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
    to_sample.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    h.list[slot]->ResourceBarrier(1, &to_sample);

    D3D12_RESOURCE_BARRIER to_rt = {};
    to_rt.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    to_rt.Transition.pResource = h.targets[slot];
    to_rt.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    to_rt.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
    to_rt.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    h.list[slot]->ResourceBarrier(1, &to_rt);

    D3D12_CPU_DESCRIPTOR_HANDLE rtv = h.rtv_heap->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += static_cast<SIZE_T>(slot) * h.rtv_stride;
    h.list[slot]->OMSetRenderTargets(1, &rtv, FALSE, nullptr);

    D3D12_VIEWPORT viewport = { 0, 0, static_cast<float>(kWindowW), static_cast<float>(kWindowH), 0, 1 };
    D3D12_RECT scissor = { 0, 0, kWindowW, kWindowH };
    h.list[slot]->RSSetViewports(1, &viewport);
    h.list[slot]->RSSetScissorRects(1, &scissor);
    h.list[slot]->SetGraphicsRootSignature(h.root);
    h.list[slot]->SetDescriptorHeaps(1, &h.srv_heap);
    h.list[slot]->SetGraphicsRootDescriptorTable(0, h.srv_gpu[slot]);
    h.list[slot]->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    h.list[slot]->DrawInstanced(3, 1, 0, 0);

    D3D12_RESOURCE_BARRIER to_present = to_rt;
    to_present.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
    to_present.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
    h.list[slot]->ResourceBarrier(1, &to_present);

    Check(h.list[slot]->Close(), "Close");
    ID3D12CommandList *lists[] = { h.list[slot] };
    h.queue->ExecuteCommandLists(1, lists);
    /* SyncInterval 0: the window must not gate the guest loop. With SyncInterval
       1 the Present blocks on the monitor's vsync, which caps the frame supply at
       the panel refresh and beats against the 70 Hz retrace seam (run 7897:
       6984 seams / 128.6 s = 54.3 fps, 135 frames slower than 25 ms; headless
       run 7896: 8064 seams / 127.4 s = 63.3 fps, 4 such frames). The only pacing
       the guest gets is its own retrace wait (HostRetraceWait), as on the real
       CRTC. Three buffers so a frame is not dropped when the display consumes
       slower than we produce, and the production rate is capped by that seam
       wait, which takes the panel refresh when a window is open
       (HostPresentRefreshHz) so there is a single schedule. */
    Check(h.swap->Present(0, 0), "Present");
    ++h.fence_value;
    Check(h.queue->Signal(h.fence, h.fence_value), "Signal");
    h.fence_at[slot] = h.fence_value;
}

}  // namespace

int HostPresentEnabled()
{
    if (g_enabled != -1)
        return g_enabled;
    /* The window is the default: the demo is meant to be watched, and the menu
       needs a keyboard to start. ITSDEMO_PRESENT=0 is the headless switch (a DX12
       failure also falls back to headless, in HostPresentOpen). */
    g_enabled = 1;
    if (const char *e = std::getenv("ITSDEMO_PRESENT"); e != nullptr && e[0] == '0')
        g_enabled = 0;
    return g_enabled;
}

double HostPresentRefreshHz()
{
    /* 0.0 until the window is open. HostRetraceWait paces the seam at this rate
       so the guest's frame supply and the swap chain share one schedule. */
    return h.hwnd != nullptr ? h.refresh_hz : 0.0;
}

void HostPresentOpen()
{
    if (h.hwnd != nullptr || !g_alive)
        return;
    try {
        HINSTANCE instance = GetModuleHandle(nullptr);
        WNDCLASSA wc = {};
        wc.lpfnWndProc = WndProc;
        wc.hInstance = instance;
        wc.lpszClassName = "ITSDEMOHost";
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        RegisterClassA(&wc);
        h.hwnd = CreateWindowA("ITSDEMOHost", "ITSDEMO", WS_OVERLAPPEDWINDOW,
                               CW_USEDEFAULT, CW_USEDEFAULT, kWindowW, kWindowH,
                               nullptr, nullptr, instance, nullptr);
        if (h.hwnd == nullptr) { g_alive = 0; return; }
        CreateDeviceAndSwap();
        ShowWindow(h.hwnd, SW_SHOW);
    } catch (int) {
        g_alive = 0;
    }
}

void HostPresentFrame()
{
    if (h.hwnd == nullptr || !g_alive)
        return;
    if (!PumpMessages())
        return;

    /* The production rate is capped by the guest's own retrace wait
       (HostRetraceWait), which is the model of the CRTC retrace wait the EXE
       does before writing the display start address. Waiting a second time here
       on the panel grid made two schedules beat against each other: 70 Hz seam
       and 60 Hz panel interleaved and the frame supply fell to 40 fps (run 7911:
       seams=5336 in 128.5 s, MOVIEBREAK Frames=4). The panel rate can be fed to
       the seam wait instead (HostPresentRefreshHz, ITSDEMO_SEAMREFRESH=1), but
       that changes where the run ends, so the default stays 70 Hz. */
    try {
        PresentFrame();
    } catch (int) {
        /* device lost etc.: continue headless */
    }
}

void HostPresentFinish(int msec)
{
    if (h.hwnd == nullptr)
        return;
    const ULONGLONG end = GetTickCount64() + static_cast<ULONGLONG>(msec);
    while (GetTickCount64() < end && g_alive) {
        PumpMessages();
        Sleep(16);
    }
}
