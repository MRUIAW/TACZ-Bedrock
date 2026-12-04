#pragma once

// Export / import macro for TaCZ-Bedrock public C++ API.
// - Building tacz.dll defines TACZ_EXPORT -> dllexport
// - Building static / unit-test binaries defines TACZ_STATIC -> empty
// - Consuming mods (hard dependency or /DELAYLOAD soft dependency) -> dllimport
#ifndef TACZ_API
#if defined(TACZ_STATIC)
#define TACZ_API
#elif defined(TACZ_EXPORT)
#define TACZ_API __declspec(dllexport)
#else
#define TACZ_API __declspec(dllimport)
#endif
#endif

#ifndef TACZ_NDAPI
#define TACZ_NDAPI [[nodiscard]] TACZ_API
#endif
