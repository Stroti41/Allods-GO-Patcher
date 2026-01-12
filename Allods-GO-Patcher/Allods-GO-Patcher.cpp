#include <windows.h>
#include <iostream>
#include <vector>

using namespace std;

// Структура для хранения патчей с индивидуальными диапазонами
struct Patch {
    const char* name;
    BYTE* searchPattern;
    BYTE* replacePattern;
    int size;
    bool applied;
    DWORD searchStart;  // Индивидуальный начальный адрес поиска
    DWORD searchEnd;    // Индивидуальный конечный адрес поиска
};

// ========== СПИСОК ПАТЧЕЙ ==========
// Патч 1: Обход проверки сертификата (диапазон где мы его нашли)
BYTE patch1_search[] = { 0x87, 0xCB, 0x00, 0x00, 0x00, 0x74, 0x72, 0x3B, 0xC7, 0x74 };
BYTE patch1_replace[] = { 0x86, 0xCB, 0x00, 0x00, 0x00, 0x74, 0x72, 0x3B, 0xC7, 0x75 };

// Патч 2: Пример другого патча с другим диапазоном
// BYTE patch2_search[] = { 0x90, 0x90, 0x90 };
// BYTE patch2_replace[] = { 0xCC, 0xCC, 0xCC };

// Патч 3: Еще один пример
// BYTE patch3_search[] = { 0x75, 0x10 };
// BYTE patch3_replace[] = { 0x74, 0x10 };

vector<Patch> patches = {
    {
        "Certificate Check Bypass",
        patch1_search,
        patch1_replace,
        sizeof(patch1_search),
        false,
        0x00BAF01C,  // Индивидуальный диапазон для этого патча
        0x00BAF09D   // Точный диапазон где мы нашли этот патч
    },
    // {
    //     "Future Patch 2", 
    //     patch2_search, 
    //     patch2_replace, 
    //     sizeof(patch2_search), 
    //     false,
    //     0x00400000,  // Свой диапазон для патча 2
    //     0x00A00000
    // },
    // {
    //     "Future Patch 3", 
    //     patch3_search, 
    //     patch3_replace, 
    //     sizeof(patch3_search), 
    //     false,
    //     0x01000000,  // Свой диапазон для патча 3
    //     0x02000000
    // },
};
// ========== КОНЕЦ СПИСКА ПАТЧЕЙ ==========

// ========== НАСТРОЙКИ ==========
const int MAX_ATTEMPTS = 100;
const int ATTEMPT_DELAY = 1000;
// ========== КОНЕЦ НАСТРОЕК ==========

bool ApplyPatch(HANDLE hProcess, Patch& patch) {
    BYTE* buffer = new BYTE[patch.size];
    bool applied = false;

    cout << "Searching for '" << patch.name << "' in range: "
        << hex << patch.searchStart << " - " << patch.searchEnd << endl;

    for (DWORD addr = patch.searchStart; addr < patch.searchEnd; addr++) {
        if (ReadProcessMemory(hProcess, (LPVOID)addr, buffer, patch.size, NULL)) {
            if (memcmp(buffer, patch.searchPattern, patch.size) == 0) {
                DWORD oldProtect;
                if (VirtualProtectEx(hProcess, (LPVOID)addr, patch.size, PAGE_EXECUTE_READWRITE, &oldProtect)) {
                    if (WriteProcessMemory(hProcess, (LPVOID)addr, patch.replacePattern, patch.size, NULL)) {
                        VirtualProtectEx(hProcess, (LPVOID)addr, patch.size, oldProtect, &oldProtect);
                        patch.applied = true;
                        applied = true;
                        cout << "SUCCESS: Applied '" << patch.name << "' at " << hex << addr << endl;
                        break;
                    }
                }
            }
        }
    }

    delete[] buffer;
    return applied;
}

DWORD FindAndApplyPatches(HANDLE hProcess) {
    DWORD totalApplied = 0;

    for (auto& patch : patches) {
        if (!patch.applied) {
            if (ApplyPatch(hProcess, patch)) {
                totalApplied++;
            }
        }
        else {
            totalApplied++; // Уже применен
        }
    }

    return totalApplied;
}

int main() {
    SetConsoleTitle(L"AOgame Patcher");

    cout << "=== AOgame AutoPatcher ===" << endl;
    cout << "Settings: " << MAX_ATTEMPTS << " attempts, " << ATTEMPT_DELAY << "ms delay" << endl;
    cout << "Loaded " << patches.size() << " patch(es)" << endl << endl;

    // Показываем информацию о патчах и их диапазонах
    for (const auto& patch : patches) {
        cout << "Patch: " << patch.name << endl;
        cout << "  Search range: " << hex << patch.searchStart << " - " << patch.searchEnd << endl;
    }
    cout << endl;

    cout << "Starting AOgame.exe..." << endl;

    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi;

    if (CreateProcessW(L"AOgame.exe", NULL, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        cout << "Game started! PID: " << pi.dwProcessId << endl;

        bool success = false;

        for (int attempt = 1; attempt <= MAX_ATTEMPTS; attempt++) {
            cout << "Attempt " << attempt << "/" << MAX_ATTEMPTS << "..." << endl;
            Sleep(ATTEMPT_DELAY);

            HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pi.dwProcessId);
            if (hProcess) {
                DWORD appliedCount = FindAndApplyPatches(hProcess);
                CloseHandle(hProcess);

                bool allApplied = true;
                for (const auto& patch : patches) {
                    if (!patch.applied) {
                        allApplied = false;
                        break;
                    }
                }

                if (allApplied) {
                    success = true;
                    cout << "=== ALL PATCHES APPLIED! ===" << endl;
                    break;
                }
                else {
                    cout << "Applied " << appliedCount << "/" << patches.size() << " patches" << endl;
                }
            }
        }

        if (!success) {
            cout << "WARNING: Some patches failed!" << endl;
            for (const auto& patch : patches) {
                if (!patch.applied) {
                    cout << " - FAILED: " << patch.name << endl;
                }
            }
        }

        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        cout << "AutoPatcher completed. Closing..." << endl;

    }
    else {
        cout << "ERROR: Cannot start AOgame.exe!" << endl;
        cout << "Press Enter to exit..." << endl;
        cin.get();
    }

    return 0;
}