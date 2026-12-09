#define WIN32_LEAN_AND_MEAN

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>

#include <stdbool.h>
#include <string.h>

static bool is_studio_listening(void) {
    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        return false;
    }

    struct sockaddr_in addr;
    ZeroMemory(&addr, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(18080);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    bool ok = (connect(sock, (const struct sockaddr *)&addr, (int)sizeof(addr)) == 0);
    closesocket(sock);
    return ok;
}

static bool launch_wsl_studio(void) {
    wchar_t cmd[] = L"wsl.exe -e bash -lc \"cd ~/tarski && ./tarski serve --port 18080\"";

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    ZeroMemory(&pi, sizeof(pi));
    si.cb = sizeof(si);

    BOOL ok = CreateProcessW(
        NULL,
        cmd,
        NULL,
        NULL,
        FALSE,
        CREATE_NO_WINDOW | DETACHED_PROCESS,
        NULL,
        NULL,
        &si,
        &pi
    );
    if (!ok) {
        return false;
    }

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return true;
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmdLine, int nCmdShow) {
    (void)hInst;
    (void)hPrev;
    (void)nCmdShow;

    bool open_report = (lpCmdLine != NULL && strstr(lpCmdLine, "--report") != NULL);
    const wchar_t *target_url = open_report
        ? L"http://127.0.0.1:18080/api/last-report"
        : L"http://127.0.0.1:18080";

    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        MessageBoxW(NULL, L"Failed to initialize Winsock.", L"TARSKI Studio", MB_OK | MB_ICONERROR);
        return 1;
    }

    bool ready = is_studio_listening();
    if (!ready) {
        if (!launch_wsl_studio()) {
            WSACleanup();
            MessageBoxW(
                NULL,
                L"Failed to start TARSKI Studio in WSL.\nEnsure wsl.exe is available and ~/tarski/tarski is built.",
                L"TARSKI Studio",
                MB_OK | MB_ICONERROR
            );
            return 1;
        }

        /* Poll 127.0.0.1:18080 every 250 ms for up to 15 seconds */
        for (int attempt = 0; attempt < 60; ++attempt) {
            Sleep(250);
            if (is_studio_listening()) {
                ready = true;
                break;
            }
        }
    }

    WSACleanup();

    if (!ready) {
        MessageBoxW(
            NULL,
            L"TARSKI Verification Studio did not respond on http://127.0.0.1:18080 within 15 seconds.\n\nVerify ~/tarski/tarski is built in WSL.",
            L"TARSKI Studio",
            MB_OK | MB_ICONERROR
        );
        return 1;
    }

    ShellExecuteW(NULL, L"open", target_url, NULL, NULL, SW_SHOWNORMAL);
    return 0;
}