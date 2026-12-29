/* Fake ViceHook.dll that does run the scripts (as fibers) and passes keys on; every native answers 0. */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#define E __declspec(dllexport)
typedef void (*key_t_)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL);
static void* mainf; static struct { void* f; void (*fn)(void); ULONGLONG due; int done; } S[8]; static int n, cur; static key_t_ K;
static uint64_t cells[32]; int vh_draws, vh_natives, vh_notes; static uint8_t* base;
static void CALLBACK go(void* p) { int i = (int)(intptr_t)p; S[i].fn(); S[i].done = 1; for (;;) SwitchToFiber(mainf); }
E void scriptRegister(HMODULE m, void (*f)(void)) { S[n].fn = f; S[n].f = CreateFiber(4 << 20, go, (void*)(intptr_t)n); n++; }
E void scriptUnregister(HMODULE m) {}
E void scriptWait(DWORD ms) { S[cur].due = GetTickCount64() + ms; SwitchToFiber(mainf); }
E void vh_frame(void) { if (!mainf) mainf = ConvertThreadToFiber(0); for (cur = 0; cur < n; ++cur) if (!S[cur].done && GetTickCount64() >= S[cur].due) SwitchToFiber(S[cur].f); }
E void vh_key(DWORD vk, int down) { if (K) K(vk, 1, 0, 0, 0, !down, !down); }
E int vh_stat(int w) { int r = w == 0 ? vh_draws : w == 1 ? vh_natives : w == 2 ? vh_notes : S[0].done; if (w == 0) vh_draws = 0; return r; }
static uint64_t nid, ar[32]; static int an, next_cam = 40;
struct Cam { int cams, born, dead, active, render, renders; float p[3], r[3]; } ; static struct Cam C; static int cam_on;
E struct Cam* vh_cam(int on) { if (on >= 0) cam_on = on; return &C; }
E void nativeInit(uint64_t id) { vh_natives++; nid = id; an = 0; }
E void nativePush64(uint64_t c) { if (an < 32) ar[an++] = c; }
static float F(int i) { float f; memcpy(&f, &ar[i], 4); return f; }
static void V(float* o, int i) { memcpy(o, &ar[i], 12); }
E uint64_t* nativeCall(void) { memset(cells, 0, sizeof cells); if (!cam_on) return cells; float v[4] = {100, 200, 30, 0};
 switch (nid) {
 case 0x6471F11FF69D8A77ull: cells[0] = 7; cells[1] = 7; break; case 0xD1F0E9882BD42914ull: cells[0] = 1; break;
 case 0x6C660BB25792A0F9ull: memcpy(cells, v, 12); break;
 case 0x15B993B9A8320786ull: cells[0] = ++next_cam; C.cams++; C.born++; break; case 0x2802AEBAB1981F49ull: C.cams--; C.dead++; break; case 0x89B028FBEAC52BA8ull: cells[0] = 1; break;
 case 0x9EC7FF3778D6A435ull: C.active += (int)ar[1] ? 1 : -1; break; case 0x1B6BD1B0CCD7EE98ull: C.render = (int)ar[0]; C.renders++; break;
 case 0x611B6219061182BEull: V(C.p, 1); break; case 0xF52878E69C20597Eull: V(C.r, 1); break; }
 return cells; }
E BOOL nativeExists(uint64_t id) { return 1; }
E void keyboardHandlerRegister(key_t_ h) { K = h; }
E void keyboardHandlerUnregister(key_t_ h) { K = 0; }
E void blockGameInput(uint32_t w) {}
E BOOL getPadState(void* p) { memset(p, 0, 12); return 0; }
E void drawRect(float a, float b, float c, float d, uint32_t e) { vh_draws++; }
E void drawText(void) { vh_draws++; }
E int createTexture(const char* p) { return 0; }
E void drawImage(void) { vh_draws++; }
E void showNotification(const char* t) { vh_notes++; printf("NOTE %s\n", t); }
E int spawnObject() { return 0; }
E int spawnVehicle() { return 0; }
E int spawnPed() { return 0; }
E int getGameVersion(void) { return 0; }
E uint32_t getHookVersion(void) { return 0x000302; }
E void logLine(const char* t) { printf("LOG %s\n", t); fflush(stdout); }
E void* getGameBase(void) { if (!base) { base = VirtualAlloc(0, 512u << 20, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); } return base; }
