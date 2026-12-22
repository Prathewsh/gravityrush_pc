// SPDX-License-Identifier: GPL-2.0-or-later
#include <assert.h>
#include "../launcher/pkg_title.h"

int main(void)
{
    unsigned char pkg[0x70] = "\177CNT";
    memcpy(pkg + 0x40, "UP9000-CUSA03694_00", 19);
    char title[10];
    assert(package_title(pkg, sizeof(pkg), title));
    assert(!strcmp(title, "CUSA03694"));
    for (size_t n = 0; n < sizeof(pkg); ++n)
        assert(!package_title(pkg, n, title));
    pkg[0x4c] = '/';
    assert(!package_title(pkg, sizeof(pkg), title));
    pkg[0] = 0;
    assert(!package_title(pkg, sizeof(pkg), title));

    unsigned char sfo[55] = {0, 'P', 'S', 'F', [8]=36, [12]=45, [16]=1, [24]=10};
    memcpy(sfo + 36, "TITLE_ID", 9);
    memcpy(sfo + 45, "CUSA03694", 10);
    assert(matching_sfo(sfo, sizeof(sfo), title));
    assert(!matching_sfo(sfo, sizeof(sfo), "CUSA01130"));
    for (size_t n = 0; n < sizeof(sfo); ++n)
        assert(!matching_sfo(sfo, n, title));
    memset(sfo + 32, 255, 4);
    assert(!matching_sfo(sfo, sizeof(sfo), title));
    return 0;
}
