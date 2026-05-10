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



/*
 *  boot_rec.h    boot/loader record
 *

 */
#ifndef _BOOT_REC_H_INCLUDED

#ifdef __cplusplus
extern "C" {
#endif
struct boot_rec_data
	{
	char			code[512-16];
	char			signature1[2];
	char			drive_type_flag;	/*	'F' or 'H' for floppy or hard disk	*/
	char			sctr_base;
	long			partition_offset;
	short unsigned	num_heads,
					sect_per_track,
					num_cyls;
	char			signature2[2];
	};

#ifdef __cplusplus
};
#endif
#define _BOOT_REC_H_INCLUDED
#endif
