// Just enough of Windows for plugin.cpp to run inside VISE's own core on Linux, with the fake OStim.
#pragma once
#include <cstdint>
#include <chrono>
typedef void* HMODULE; typedef unsigned DWORD; typedef unsigned long long ULONGLONG; typedef const wchar_t* LPCWSTR;
#define __declspec(x) __attribute__((visibility("default")))
#define GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS 4
#define GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT 2
inline ULONGLONG GetTickCount64() { return 1 + std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void* fake_get(uint32_t);
inline HMODULE GetCurrentProcess() { return nullptr; }
inline int EnumProcessModules(HMODULE, HMODULE* m, DWORD, DWORD* n) { m[0] = (void*)1; *n = sizeof(void*); return 1; }
inline void* GetProcAddress(HMODULE, const char*) { return (void*)fake_get; }
inline int GetModuleHandleExW(DWORD, LPCWSTR, HMODULE* m) { *m = (void*)1; return 1; }
