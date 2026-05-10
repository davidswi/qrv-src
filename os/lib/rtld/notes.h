/*
 * Stub notes.h for QRV-OS — ELF note processing stubs.
 */
#ifndef RTLD_NOTES_H
#define RTLD_NOTES_H

/* QRV-OS does not use FreeBSD-style ELF notes for ABI tagging.
 * digest_notes is declared in rtld.h as:
 *   void digest_notes(Obj_Entry *, Elf_Addr, Elf_Addr);
 * We provide an empty inline definition here. */

#endif
