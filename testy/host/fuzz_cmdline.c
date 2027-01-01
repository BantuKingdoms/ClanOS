/* libFuzzer harness for c1_cmdline (Makefile: fuzz). Arbitrary bytes as the command line,
 * several keys and output sizes; ASan/UBSan catch memory errors, asserts catch logic errors. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "c1_cmdline.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static const char *const keys[] = { "c1.rdzen", "a", "c1.rdzen.x" };
    char out[C1_CMDLINE_VALUE_MAX];
    size_t outsz = size > 0 ? (size_t)(data[0] % sizeof out) + 1 : sizeof out;
    size_t k;
    for (k = 0; k < sizeof keys / sizeof keys[0]; k++) {
        enum c1_cmdline_result r = c1_cmdline_get((const char *)data, size, keys[k], out, outsz);
        if (strnlen(out, outsz) >= outsz)
            abort(); /* output must always be NUL-terminated */
        if (r != C1_CMDLINE_FOUND && out[0] != '\0')
            abort();
        if (r == C1_CMDLINE_FOUND)
            (void)c1_valid_block_device(out);
    }
    return 0;
}
