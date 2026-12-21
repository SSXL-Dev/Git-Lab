/* WolfCore-Engine.exe: the one way into WolfCore Engine on Windows.
 * No arguments: opens the launcher window (platform\launcher.ps1, Windows PowerShell).
 * "sp", "mp" or "coop" (plus engine arguments): starts that game through bin\wolfcore.bat. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show)
{
    char self[MAX_PATH], dir[MAX_PATH], line[8192];
    char *slash;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    DWORD flags;
    DWORD n = GetModuleFileNameA(NULL, self, MAX_PATH);
    (void)inst; (void)prev; (void)show;

    if (n == 0 || n >= MAX_PATH) return 1;
    strcpy(dir, self);
    slash = strrchr(dir, '\\');
    if (!slash) return 1;
    *slash = 0;
    SetCurrentDirectoryA(dir);

    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    if (cmd && *cmd) {
        snprintf(line, sizeof(line), "cmd.exe /c \"\"%s\\bin\\wolfcore.bat\" %s\"", dir, cmd);
        si.wShowWindow = SW_SHOWNORMAL;
        flags = 0;
    } else {
        snprintf(line, sizeof(line),
                 "powershell.exe -NoProfile -ExecutionPolicy Bypass -STA -WindowStyle Hidden -File \"%s\\platform\\launcher.ps1\"", dir);
        si.wShowWindow = SW_HIDE;
        flags = CREATE_NO_WINDOW;
    }
    if (!CreateProcessA(NULL, line, NULL, NULL, FALSE, flags, NULL, dir, &si, &pi)) {
        MessageBoxA(NULL, "WolfCore Engine could not start its launcher.\nUnzip the whole folder first and start WolfCore-Engine.exe from inside it.",
                    "WolfCore Engine", MB_ICONERROR | MB_OK);
        return 1;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}
