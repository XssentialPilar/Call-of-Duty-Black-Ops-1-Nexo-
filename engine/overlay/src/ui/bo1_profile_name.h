#pragma once

namespace bo1pad {
// Mode handoff data, not part of the profile on disk or a network packet.
using TemporaryNames = char[8][17];
const char *primaryAlias() noexcept;
void importProfileNames(const TemporaryNames *source);
void exportProfileNames(TemporaryNames &dest);
}
