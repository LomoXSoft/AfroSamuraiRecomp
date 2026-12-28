// afrorecomp - ReXGlue Recompiled Project

#include "generated/default/afrorecomp_init.h"

#include "afrorecomp_app.h"

// Laptops with two graphics cards: ask the NVIDIA and AMD drivers for the fast
// one. They look for these names in the executable; the GPU plugin exports them
// too, but it is a DLL. The runtime also prefers a dedicated card by itself.
#ifdef _WIN32
extern "C" {
__declspec(dllexport) extern const unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) extern const int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

REX_DEFINE_APP(afrorecomp, AfrorecompApp::Create)
