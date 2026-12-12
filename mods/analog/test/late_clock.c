#include <stdint.h>
#include <stdlib.h>

int64_t __real_tgc_mono_ms(void);
int64_t __wrap_tgc_mono_ms(void) {
    static int64_t offset = INT64_C(1) << 32;
    if (getenv("TG_TEST_SEARCH_TIMEOUT")) offset += 41000;
    return __real_tgc_mono_ms() + offset;
}
