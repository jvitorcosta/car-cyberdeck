// blobs.h: a file is read into PSRAM the first time it's asked for and kept until forgotten. The card
// must be mounted at that first ask: the boot reads the opening's files ahead (preload) and the
// screens' fonts while it is.
#include <cstring>
#include "blobs.h"
#include "sdcard.h"

namespace media {
namespace {
constexpr int MAX_KEPT = 20;   // an opening's dozen files and the two fonts
struct Kept {
    char name[24];
    sdcard::Blob blob;
};
Kept s_kept[MAX_KEPT];
int s_count = 0;
}  // namespace

void begin() {}

Blob get(const char* name) {
    for (int i = 0; i < s_count; ++i)
        if (strcmp(s_kept[i].name, name) == 0) return {s_kept[i].blob.data, s_kept[i].blob.size};
    if (s_count >= MAX_KEPT) return {nullptr, 0};
    const sdcard::Blob b = sdcard::load(name);
    if (!b.data) return {nullptr, 0};
    strlcpy(s_kept[s_count].name, name, sizeof s_kept[s_count].name);
    s_kept[s_count].blob = b;
    ++s_count;
    return {b.data, b.size};
}

bool preload(const char* name) { return get(name).data != nullptr; }

void forget(const char* name) {
    for (int i = 0; i < s_count; ++i) {
        if (strcmp(s_kept[i].name, name) != 0) continue;
        sdcard::release(s_kept[i].blob);
        s_kept[i] = s_kept[--s_count];
        return;
    }
}
}  // namespace media
