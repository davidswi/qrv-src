/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2019 Western Digital Corporation or its affiliates.
 *
 * Authors:
 *   Anup Patel <anup.patel@wdc.com>
 */

OUTPUT_ARCH(riscv)
ENTRY(_start)

KERNEL_VIRT_BASE = 0xFFFFFFC000000000;

SECTIONS
{
	. = 0xFFFFFFC080200000;

	. = ALIGN(0x1000);

	/* Beginning of the code section */

	.text : AT(ADDR(.text) - KERNEL_VIRT_BASE)
	{
		PROVIDE(_text_start = .);
		KEEP(*head.o(.text))
		*(.text .text.*)
		PROVIDE(_text_end = .);
	}

	/* Trampoline: page-aligned, exactly one 4KB page.
	 * Mapped at TRAMPOLINE VA in both kernel and user page tables.
	 * Contains the SATP-switching trap entry/exit code. */
	. = ALIGN(0x1000);
	.trampoline : AT(ADDR(.trampoline) - KERNEL_VIRT_BASE)
	{
		PROVIDE(_trampoline = .);
		*(.trampoline)
		. = ALIGN(0x1000);
		PROVIDE(_trampoline_end = .);
	}

	. = ALIGN(0x1000); /* Ensure next section is page aligned */

	/* End of the code sections */

	/* Beginning of the read-only data sections */

	. = ALIGN(0x1000); /* Ensure next section is page aligned */

	.rodata : AT(ADDR(.rodata) - KERNEL_VIRT_BASE)
	{
		PROVIDE(_rodata_start = .);
		*(.srodata .srodata.*)
		*(.rodata .rodata.*)
		. = ALIGN(8);
		PROVIDE(_rodata_end = .);
	}

	/* End of the read-only data sections */

	/* Beginning of the read-write data sections */

	. = ALIGN(0x1000); /* Ensure next section is page aligned */

	.data : AT(ADDR(.data) - KERNEL_VIRT_BASE)
	{
		PROVIDE(_data_start = .);
		*(.sdata .sdata.*)
		*(.data .data.*)
		*(.readmostly.data)
		*(*.data)
		. = ALIGN(8);

		PROVIDE(_data_end = .);
	}

	. = ALIGN(0x1000); /* Ensure next section is page aligned */

	.bss : AT(ADDR(.bss) - KERNEL_VIRT_BASE)
	{
		PROVIDE(_bss_start = .);
		*(.sbss .sbss.*)
		*(.bss .bss.*)
		. = ALIGN(8);
		PROVIDE(_bss_end = .);
	}

	/* End of the read-write data sections */

	. = ALIGN(0x1000);

	/* Kernel symbol table (for in-kernel ELF linker).
	 * EXPORT_SYMBOL() emits entries into .ksymtab.<name> sections;
	 * SORT() keeps them alphabetical for binary search.
	 * KEEP() prevents --gc-sections from discarding the entries. */
	.ksymtab ALIGN(8) : AT(ADDR(.ksymtab) - KERNEL_VIRT_BASE)
	{
		PROVIDE(__ksymtab_start = .);
		KEEP(*(SORT(.ksymtab.*)))
		PROVIDE(__ksymtab_end = .);
	}

	. = ALIGN(0x1000); /* Need this to create proper sections */

	PROVIDE(_end = .);
}
