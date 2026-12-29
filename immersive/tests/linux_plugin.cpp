#include "../src/plugin.cpp"
#include "fake_ostim.h"
void* fake_get(uint32_t) { return (void*)fake::api(); }
extern "C" __attribute__((visibility("default"))) void test_want(int w) { fake::want = w; }
extern "C" __attribute__((visibility("default"))) void test_banner() { fake::s.bannerId += 2; std::strcpy(fake::s.banner, "A message of OStim"); }
