// Ported from LANHelper-Tesla (matteofo/LANHelper-Tesla). Not currently wired
// into the menu -- see the commented-out "Use XLink Kai" entry in main.cpp.
// Kept compiling so it's a one-line uncomment away if XLink Kai support is
// wanted later.
#pragma once

#include <iostream>
#include <cstdint>

#include <switch.h>
#include "ipglobal.hpp"

namespace xlink {
    std::string getIPString(ipglobal::mac_addr hwaddr);
    Result setIPAddress(ipglobal::mac_addr hwaddr);
}
