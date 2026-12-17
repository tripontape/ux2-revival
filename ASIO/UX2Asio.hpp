#pragma once

#include <windows.h>
#include "asiosys.h"
#include "asio.h"
#include "iasiodrv.h"

inline constexpr CLSID UX2Class{
    0xD4521A27, 0xA2C1, 0x4D7B, {0xB9, 0x6A, 0x74, 0x60, 0xF8, 0x2F, 0x70, 0x5D}
};
inline constexpr char UX2Name[] = "UX2 Revival";
inline constexpr wchar_t UX2ClassString[] = L"{D4521A27-A2C1-4D7B-B96A-7460F82F705D}";


