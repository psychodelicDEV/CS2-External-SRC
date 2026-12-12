#pragma once

#include <Windows.h>
#include <TlHelp32.h>
#include <cstdint>

namespace memory {
    inline HANDLE    gHandle = nullptr;
    inline uintptr_t pID = 0;

    uintptr_t GetProcID(const wchar_t* process);
    uintptr_t GetModuleBaseAddress(uintptr_t procID, const wchar_t* module);

    template <typename T>
    T Read(uintptr_t address) {
        T ret{};
        if (!gHandle) return ret;
        ReadProcessMemory(gHandle, (LPCVOID)address, &ret, sizeof(T), nullptr);
        return ret;
    }

    inline bool ReadArray(uintptr_t address, void* buffer, SIZE_T size) {
        if (!gHandle || !buffer || size == 0) return false;
        SIZE_T bytesRead = 0;
        if (!ReadProcessMemory(gHandle, (LPCVOID)address, buffer, size, &bytesRead))
            return false;
        return bytesRead > 0;
    }

    inline bool ReadBlock(uintptr_t address, void* buffer, SIZE_T size) {
        if (!gHandle || !buffer || size == 0) return false;
        SIZE_T bytesRead = 0;
        BOOL ok = ReadProcessMemory(gHandle, (LPCVOID)address, buffer,
            size, &bytesRead);
        return ok && bytesRead == size;
    }

    template <typename T>
    bool Write(uintptr_t address, T value) {
        if (!gHandle) return false;
        return WriteProcessMemory(gHandle,
            reinterpret_cast<LPVOID>(address),
            &value, sizeof(T), nullptr);
    }
}