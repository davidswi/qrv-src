#include <startup.h>
#include <startup_proto.h>

/**
 * Return the number of bits this machine/platform supports.
 */
unsigned arch_max_paddr_bits(void)
{
    return 39;
}
