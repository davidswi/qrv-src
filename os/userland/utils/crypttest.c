/*
 * crypttest — non-interactive smoke for libc's crypt(3).
 *
 * Hashes a few known plaintext / salt pairs and compares against
 * reference values produced on the host by `mkpasswd -m sha-512`.
 * Exits 0 on full success, 1 on any mismatch — usable from
 * level1.sh as a boot-time check.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <crypt.h>
#include <stdio.h>
#include <string.h>

struct vec {
    const char *plain;
    const char *salt;
    const char *expected;
};

static const struct vec vectors[] = {
    {
        .plain    = "QRVsys",
        .salt     = "$6$qrvtest1",
        .expected = "$6$qrvtest1$tM7VFPAoG8G.H1tXp/tj7eZIq13j6BryUJEiR1rwBCEKCPH2qOE5KcN8rQCtvzbPGghi37dUKyxzlVQjQtHCq/",
    },
    {
        .plain    = "VRQ!",
        .salt     = "$6$qrvtest2",
        .expected = "$6$qrvtest2$hUhFNw.2Y7fS0UajaYjOn6xMrlMzatbg/0BoPI5pN4oHZ3bvNe0gCavQmWKGQAg3EE8PuxNFuDXOYuRkodlhd0",
    },
};
#define NVEC (sizeof(vectors) / sizeof(vectors[0]))

int
main(void)
{
    size_t i;
    int    failures = 0;

    for (i = 0; i < NVEC; i++) {
        char *got = crypt(vectors[i].plain, vectors[i].salt);
        if (!got) {
            printf("crypttest: vector %zu: crypt() returned NULL\n", i);
            failures++;
            continue;
        }
        if (strcmp(got, vectors[i].expected) != 0) {
            printf("crypttest: vector %zu: MISMATCH\n", i);
            printf("           plain:    %s\n", vectors[i].plain);
            printf("           salt:     %s\n", vectors[i].salt);
            printf("           expected: %s\n", vectors[i].expected);
            printf("           got:      %s\n", got);
            failures++;
            continue;
        }
        printf("crypttest: vector %zu: OK\n", i);
    }

    if (failures == 0) {
        printf("crypttest: all %zu vectors pass.\n", NVEC);
        return 0;
    }
    printf("crypttest: %d failure(s) of %zu.\n", failures, NVEC);
    return 1;
}
