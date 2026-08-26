// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#pragma once

#ifdef DREITON_STATIC
#define DREITON_EXPORT
#define DREITON_IMPORT
#else
#ifdef _WIN32
#define DREITON_EXPORT __declspec(dllexport)
#define DREITON_IMPORT __declspec(dllimport)
#else
#define DREITON_EXPORT __attribute__((visibility("default")))
#define DREITON_IMPORT
#endif
#endif

#ifndef DREITON_API
#ifdef DREITON_IMPLEMENT
#define DREITON_API DREITON_EXPORT
#else
#define DREITON_API DREITON_IMPORT
#endif
#endif
