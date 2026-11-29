#include "halflevel.h"

namespace halflevel {
void stereo(const int16_t* mono, size_t n, int16_t* out2n) {
    for (size_t i = 0; i < n; ++i) out2n[2 * i] = out2n[2 * i + 1] = static_cast<int16_t>(mono[i] / 2);
}
}  // namespace halflevel
