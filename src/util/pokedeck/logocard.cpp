#include "logocard.h"

namespace logocard {
int frame(uint32_t ms, int fps, int count, uint32_t soundMs, int tail) {
    if (count <= 0 || fps <= 0) return count > 0 ? count : 0;
    if (tail > count - 1) tail = count - 1;
    if (tail < 0) tail = 0;
    const int lit = count - tail - 1;   // the last frame before the fade-out
    const uint64_t cardAt = static_cast<uint64_t>(lit + 1) * 1000 / fps;
    const uint64_t tailMs = static_cast<uint64_t>(tail) * 1000 / fps;
    const uint64_t soundAt = soundMs > tailMs ? soundMs - tailMs : 0;
    const uint64_t fadeAt = cardAt > soundAt ? cardAt : soundAt;
    if (ms < fadeAt) {
        const uint64_t i = static_cast<uint64_t>(ms) * fps / 1000;
        return i < static_cast<uint64_t>(lit) ? static_cast<int>(i) : lit;
    }
    const uint64_t i = lit + 1 + (ms - fadeAt) * fps / 1000;
    return i < static_cast<uint64_t>(count) ? static_cast<int>(i) : count;
}
}  // namespace logocard
