/*
 * QRV Operating System: adaptation of QNX 6.4.1 for 64-bit RISC-V and x86_64.
 *
 * Original copyright:
 *     (c) 2008 QNX Software Systems Ltd. All rights reserved.
 *     SPDX-License-Identifier: QNX-QCL-2.0
 *
 * Modifications copyright:
 *     (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 *
 * See the Licenses/ directory at the project top for license texts.
 */

#ifndef _PTHREAD_KEY_INCLUDED
#define _PTHREAD_KEY_INCLUDED

#include <pthread.h>

#define _KEY_NONE			((_key_destructor_t)-1)

typedef void				(* _key_destructor_t)(void *);
typedef int					_key_count_t;

extern _key_count_t			_key_count;
extern _key_destructor_t	*_key_destructor;
extern pthread_mutex_t		_key_mutex;

extern void					_key_delete(pthread_key_t);

#endif
