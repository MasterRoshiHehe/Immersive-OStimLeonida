#include <windows.h>
extern "C" __declspec(dllexport) int vise_core_get_gameui_api(void* o, unsigned n){ using F=int(*)(void*,unsigned); return ((F)(void*)GetProcAddress(GetModuleHandleW(nullptr),"vise_core_get_gameui_api"))(o,n);}
