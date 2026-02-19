// Dear ImGui: standalone example application for Windows API + DirectX 11
//mic
#pragma comment(linker, "/SUBSYSTEM:windows /ENTRY:mainCRTStartup")
#define WIN32_LEAN_AND_MEAN //warning handler

#include <winsock2.h>
#include <ws2tcpip.h>
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include <d3d11.h>
#include <tchar.h>
#include <portaudio.h>
#include <thread>
#include <atomic>
#include <string>
#include <vector>
#include <cmath>
#include <chrono> 


#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")


std::atomic<bool> g_AppRunning(true);       
std::atomic<bool> g_ShouldConnect(false);   
std::atomic<bool> g_IsConnected(false);     
std::atomic<float> g_CurrentVolume(0.0f);   
std::atomic<int>  g_DebugBytesReceived(0);  
char g_TargetIP[64] = "192.168.X.XXX";      
int  g_TargetPort = 12345;                  
char g_DebugStatus[128] = "RDY";         


#define SAMPLE_RATE 44100
#define FRAMES_PER_BUFFER 8192 


static ID3D11Device* g_pd3dDevice = nullptr;
static ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
static IDXGISwapChain* g_pSwapChain = nullptr;
static bool                     g_SwapChainOccluded = false;
static UINT                     g_ResizeWidth = 0, g_ResizeHeight = 0;
static ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;


bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);


//cable
int findVBCableDevice() {
    int numDevices = Pa_GetDeviceCount();
    for (int i = 0; i < numDevices; i++) {
        const PaDeviceInfo* deviceInfo = Pa_GetDeviceInfo(i);
        if (deviceInfo->maxOutputChannels > 0) {
            std::string name = deviceInfo->name;
            if (name.find("CABLE Input") != std::string::npos ||
                name.find("VB-Audio") != std::string::npos) {
                return i;
            }
        }
    }
    return Pa_GetDefaultOutputDevice();
}


void AudioWorker() {
    
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);

    //Portaudiolib
    Pa_Initialize();

    int deviceIndex = findVBCableDevice();
    PaStreamParameters outputParameters;
    outputParameters.device = deviceIndex;
    outputParameters.channelCount = 1;
    outputParameters.sampleFormat = paInt16;
    outputParameters.suggestedLatency = Pa_GetDeviceInfo(deviceIndex)->defaultLowOutputLatency;
    outputParameters.hostApiSpecificStreamInfo = NULL;

    PaStream* stream = nullptr;
    Pa_OpenStream(&stream, NULL, &outputParameters, SAMPLE_RATE, FRAMES_PER_BUFFER, paClipOff, NULL, NULL);

    std::vector<short> buffer(FRAMES_PER_BUFFER * 2);
    SOCKET clientSocket = INVALID_SOCKET;
    sockaddr_in serverAddr;

    
    auto lastHandshakeTime = std::chrono::steady_clock::now();
    bool streamStarted = false;

    while (g_AppRunning) {

       
        if (!g_ShouldConnect) {
            if (g_IsConnected) {
                g_IsConnected = false;
                streamStarted = false;
                if (stream) Pa_StopStream(stream);
                if (clientSocket != INVALID_SOCKET) { closesocket(clientSocket); clientSocket = INVALID_SOCKET; }
                snprintf(g_DebugStatus, 128, "Rozlaczono.");
                g_DebugBytesReceived = 0;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }

        
        if (!g_IsConnected) {
            clientSocket = socket(AF_INET, SOCK_DGRAM, 0);

            
            DWORD timeout = 100;
            setsockopt(clientSocket, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof timeout);

            serverAddr.sin_family = AF_INET;

            //port
            serverAddr.sin_port = htons(g_TargetPort);

            inet_pton(AF_INET, g_TargetIP, &serverAddr.sin_addr);

            g_IsConnected = true;
            snprintf(g_DebugStatus, 128, "Laczenie z %s:%d...", g_TargetIP, g_TargetPort);
        }

        //lapa
        auto now = std::chrono::steady_clock::now();
        if (std::chrono::duration_cast<std::chrono::milliseconds>(now - lastHandshakeTime).count() > 500) {

            //connect
            const char* msg = "CONNECT";
            sendto(clientSocket, msg, strlen(msg), 0, (sockaddr*)&serverAddr, sizeof(serverAddr));

            lastHandshakeTime = now;

            
            if (!streamStarted) {
                snprintf(g_DebugStatus, 128, "Sending 'CONNECT'...");
            }
        }

        
        sockaddr_in fromAddr;
        int fromLen = sizeof(fromAddr);
        int bytes = recvfrom(clientSocket, (char*)buffer.data(), buffer.size() * sizeof(short), 0, (sockaddr*)&fromAddr, &fromLen);

        g_DebugBytesReceived = bytes; 

        if (bytes > 0) {
            
            if (!streamStarted) {
                Pa_StartStream(stream);
                streamStarted = true;
                snprintf(g_DebugStatus, 128, "Audio!");
            }

            unsigned long frames = bytes / sizeof(short);
            Pa_WriteStream(stream, buffer.data(), frames);

            //debug
            float sum = 0;
            for (int i = 0; i < frames; i++) sum += abs(buffer[i]);
            g_CurrentVolume = (sum / frames) / 5000.0f;
            if (g_CurrentVolume > 1.0f) g_CurrentVolume = 1.0f;

        }
        else {
            //exc
            int error = WSAGetLastError();
            if (error != WSAETIMEDOUT) {
             
                snprintf(g_DebugStatus, 128, "Blad sieci: %d", error);
            }
          
        }
    }

    
    if (stream) Pa_CloseStream(stream);
    Pa_Terminate();
    if (clientSocket != INVALID_SOCKET) closesocket(clientSocket);
    WSACleanup();
}

// imgui
int main(int, char**)
{
    ImGui_ImplWin32_EnableDpiAwareness();
    float main_scale = ImGui_ImplWin32_GetDpiScaleForMonitor(::MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));

    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr, L"ImGui Example", nullptr };
    ::RegisterClassExW(&wc);
    HWND hwnd = ::CreateWindowW(wc.lpszClassName, L"Odbiornik Audio PC", WS_OVERLAPPEDWINDOW, 100, 100, (int)(600 * main_scale), (int)(500 * main_scale), nullptr, nullptr, wc.hInstance, nullptr);

    if (!CreateDeviceD3D(hwnd))
    {
        CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    ::ShowWindow(hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.ScaleAllSizes(main_scale);

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    std::thread audioThread(AudioWorker);
    audioThread.detach();

    ImVec4 clear_color = ImVec4(0.10f, 0.10f, 0.10f, 1.00f);

    bool done = false;
    while (!done)
    {
        MSG msg;
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;

        if (g_SwapChainOccluded && g_pSwapChain->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED)
        {
            ::Sleep(10);
            continue;
        }
        g_SwapChainOccluded = false;

        if (g_ResizeWidth != 0 && g_ResizeHeight != 0)
        {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, g_ResizeWidth, g_ResizeHeight, DXGI_FORMAT_UNKNOWN, 0);
            g_ResizeWidth = g_ResizeHeight = 0;
            CreateRenderTarget();
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        //gui
        {
            ImGui::SetNextWindowPos(ImVec2(0, 0));
            ImGui::SetNextWindowSize(io.DisplaySize);
            ImGui::Begin("MainPanel", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoResize);
            ImGui::Text("mikrophone");
            ImGui::Separator();
            ImGui::Spacing();
            ImGui::Text("IP Telefonu:");
            ImGui::InputText("##IP", g_TargetIP, IM_ARRAYSIZE(g_TargetIP));
            ImGui::Spacing();
            ImGui::Text("Port:");
            if (g_IsConnected) ImGui::BeginDisabled();
            ImGui::InputInt("##Port", &g_TargetPort, 0, 0);
            if (g_IsConnected) ImGui::EndDisabled();
            ImGui::Spacing();
            if (g_IsConnected) {
                ImGui::PushStyleColor(ImGuiCol_Button, (ImVec4)ImColor::HSV(0.0f, 0.6f, 0.6f)); // Czerwony
                if (ImGui::Button("STOP", ImVec2(-1, 50))) {
                    g_ShouldConnect = false;
                }
                ImGui::PopStyleColor();
            }
            else {
                ImGui::PushStyleColor(ImGuiCol_Button, (ImVec4)ImColor::HSV(0.4f, 0.6f, 0.6f)); // Zielony
                if (ImGui::Button("START", ImVec2(-1, 50))) {
                    g_ShouldConnect = true;
                }
                ImGui::PopStyleColor();
            }

            ImGui::Spacing();
            ImGui::Separator();

            //debug
            ImGui::TextColored(ImVec4(1, 1, 0, 1), "DEBUG:");
            ImGui::Text("Status: %s", g_DebugStatus);

            int bytes = g_DebugBytesReceived.load();
            if (bytes > 0)
                ImGui::TextColored(ImVec4(0, 1, 0, 1), "Reciving Packets: %d bytes", bytes);
            else if (bytes < 0)
                ImGui::TextColored(ImVec4(1, 0, 0, 1), "badbyte");
            else
                ImGui::TextColored(ImVec4(0.5, 0.5, 0.5, 1), "No Bytes");
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Text("Audio Check:");
            float vol = g_CurrentVolume.load();
            ImGui::ProgressBar(vol, ImVec2(-1, 20.0f));

            ImGui::End();
        }

        ImGui::Render();
        const float clear_color_with_alpha[4] = { clear_color.x * clear_color.w, clear_color.y * clear_color.w, clear_color.z * clear_color.w, clear_color.w };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color_with_alpha);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        g_pSwapChain->Present(1, 0);
    }

    g_AppRunning = false;
    if (audioThread.joinable()) audioThread.join();

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    CleanupDeviceD3D();
    ::DestroyWindow(hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);

    return 0;
}

//imguihelp
bool CreateDeviceD3D(HWND hWnd)
{
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createDeviceFlags = 0;
    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res == DXGI_ERROR_UNSUPPORTED)
        res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res != S_OK)
        return false;

    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D()
{
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void CreateRenderTarget()
{
    ID3D11Texture2D* pBackBuffer;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
    pBackBuffer->Release();
}

void CleanupRenderTarget()
{
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg)
    {
    case WM_SIZE:
        if (wParam == SIZE_MINIMIZED)
            return 0;
        g_ResizeWidth = (UINT)LOWORD(lParam);
        g_ResizeHeight = (UINT)HIWORD(lParam);
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU)
            return 0;
        break;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}