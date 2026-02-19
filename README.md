# WiFi Microphone (Android -> PC)

Streams audio from Android microphone to Windows PC via WiFi (UDP).

## Features
- 🎙️ **Android App:** Kotlin, Foreground Service (works with screen off).
- 💻 **PC Receiver:** C++, DirectX 11 (ImGui), PortAudio, Winsock.
- ⚡ **Low Latency:** Optimized UDP packets and buffer management(make sure to set latency in vb-cable).

## How to use
1. Install **VB-Cable** driver on Windows.
2. Open the App on Android, enter Port (12345 default), and click START.
3. Run app on PC.
4. On PC app enter phone IP and Port, click START
