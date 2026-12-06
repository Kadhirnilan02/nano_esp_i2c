#if defined(ARDUINO)
#include "hal/critical_section.h"

portMUX_TYPE hal::g_mux = portMUX_INITIALIZER_UNLOCKED;
#endif
