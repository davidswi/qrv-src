/* SPDX-License-Identifier: LicenseRef-QNX-QCL-2.0 */
#include <string.h>

LIBC_WEAK(straddstr, __straddstr);

int straddstr(const char *str, int len, char **pbuf, size_t *pmaxbuf)
{
    int nbytes;
    char *buf;

    if (len == 0 && str) {
        len = (int) strlen(str);
    }
    nbytes = len;
    if ((buf = *pbuf) && *pmaxbuf > 0) {
        if (str) {
            while (*pmaxbuf > 1 && nbytes--) {
                (*pmaxbuf)--;
                *buf++ = *str++;
            }
        }
        *buf = '\0';
        *pbuf = buf;
    }
    return len;
}
