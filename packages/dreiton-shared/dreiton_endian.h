// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#pragma once

#include "stdext_endian.h"

#ifdef STDEXT_LITTLE_ENDIAN
#define DREITON_BSWAP16
#define DREITON_BSWAP32
#define DREITON_BSWAP64
#else
#define DREITON_BSWAP16 STDEXT_BSWAP16
#define DREITON_BSWAP32 STDEXT_BSWAP32
#define DREITON_BSWAP64 STDEXT_BSWAP64
#endif
