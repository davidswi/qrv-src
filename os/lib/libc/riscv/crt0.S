/*
 * crt0.S — C runtime startup for QRV-OS user-space programs (RISC-V 64)
 *
 * Entry point: _start
 *
 * When invoked by the dynamic linker (rtld):
 *   a0 = initial_sp  — stack pointer as set up by the kernel
 *   a1 = obj_main    — rtld-internal Obj_Entry *, not used here
 *   a2 = cleanup     — exit hook (may be NULL), not used here
 *
 * Stack layout at initial_sp (ELF/LP64 convention):
 *   0(sp): argc         (unsigned long, 8 bytes)
 *   8(sp): argv[0] ... argv[argc-1], NULL
 *          envp[0] ... envp[nenv-1], NULL
 *          auxv entries
 *
 * SPDX-License-Identifier: Apache-2.0
 */

    .section .text
    .globl _start
    .type _start, @function
_start:
    /* Clear frame pointer for stack-unwinding */
    li      s0, 0

    /*
     * Restore sp to the initial stack pointer that the kernel built.
     * rtld may have adjusted sp during its own operation.
     */
    mv      sp, a0

    /* Decode argc, argv, envp from the stack */
    ld      a0, 0(sp)           /* argc (64-bit long) */
    addi    a1, sp, 8           /* argv = &sp[1] */
    slli    t0, a0, 3           /* argc * 8 */
    add     a2, a1, t0          /* &argv[argc] — NULL terminator slot */
    addi    a2, a2, 8           /* envp = address after that NULL */

    /* Save envp → environ */
    la      t1, environ
    sd      a2, 0(t1)

    /* Save argc/argv/envp across the syschan init call */
    mv      s1, a0
    mv      s2, a1
    mv      s3, a2

    /* Register the per-process system channel with taskman */
    call    __qrv_syschan_init

    /* Restore argc/argv/envp and call main */
    mv      a0, s1
    mv      a1, s2
    mv      a2, s3
    call    main

    /* main returned — call exit() with its return value */
    call    exit

    /* Should never reach here */
    ebreak

    .size _start, . - _start
