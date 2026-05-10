/*
 * Copyright (c) The FreeBSD Project. All rights reserved.
 * SPDX-License-Identifier: BSD-2-Clause
 * Adapted for QRV-OS.
 */

/*
 * Semi-public interface from thread libraries to rtld for managing
 * TLS.
 */

#ifndef _RTLD_TLS_H_
#define	_RTLD_TLS_H_

/*
 * Allocate a TLS block for a new thread. The memory allocated will
 * include 'tcbsize' bytes aligned to a 'tcbalign' boundary (in bytes)
 * for the thread library's private purposes. The location of the TCB
 * block is returned by this function. For architectures using
 * 'Variant I' TLS, the thread local storage follows the TCB, and for
 * 'Variant II', the thread local storage precedes it. For
 * architectures using the 'Variant II' model (e.g. i386, amd64) the
 * TCB must begin with two pointer fields which are used by rtld for
 * its TLS implementation. For the 'Variant I' model, the TCB must
 * begin with a single pointer field for rtld's implementation.
 *
 * If the value of 'oldtls' is non-NULL, the new TLS block will be
 * initialised using the values contained in 'oldtls' and 'oldtls'
 * will be freed. This is typically used when initialising a thread
 * library to migrate from using the initial bootstrap TLS block
 * created by rtld to one which contains suitable thread library
 * private data.
 *
 * The value returned from this function is suitable for installing
 * directly into the thread pointer register.
 */
void *_rtld_allocate_tls(void *oldtls, size_t tcbsize, size_t tcbalign) __exported;

/*
 * Free a TLS block allocated using _rtld_allocate_tls(). The tcbsize
 * and tcbalign parameters must be the same as those used to allocate
 * the block.
 */
void _rtld_free_tls(void *tcb, size_t tcbsize, size_t tcbalign) __exported;

#endif
