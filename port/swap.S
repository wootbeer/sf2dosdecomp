/* swap.S - void stack_swap(void **from, void *to): see stack.c. It keeps what the C of each system wants kept */
#if defined(__APPLE__) || (defined(_WIN32) && !defined(__x86_64__))
#define NAME _stack_swap
#else
#define NAME stack_swap
#endif
    .text
    .globl NAME
#if defined(__x86_64__) && defined(_WIN32)
    .p2align 4
NAME:
    pushq %rbp; pushq %rbx; pushq %rdi; pushq %rsi; pushq %r12; pushq %r13; pushq %r14; pushq %r15
    subq $168, %rsp
    movups %xmm6, (%rsp); movups %xmm7, 16(%rsp); movups %xmm8, 32(%rsp); movups %xmm9, 48(%rsp); movups %xmm10, 64(%rsp)
    movups %xmm11, 80(%rsp); movups %xmm12, 96(%rsp); movups %xmm13, 112(%rsp); movups %xmm14, 128(%rsp); movups %xmm15, 144(%rsp)
    stmxcsr 160(%rsp)
    fnstcw 164(%rsp)
    movq %rsp, (%rcx)
    movq %rdx, %rsp
    ldmxcsr 160(%rsp)
    fldcw 164(%rsp)
    movups (%rsp), %xmm6; movups 16(%rsp), %xmm7; movups 32(%rsp), %xmm8; movups 48(%rsp), %xmm9; movups 64(%rsp), %xmm10
    movups 80(%rsp), %xmm11; movups 96(%rsp), %xmm12; movups 112(%rsp), %xmm13; movups 128(%rsp), %xmm14; movups 144(%rsp), %xmm15
    addq $168, %rsp
    popq %r15; popq %r14; popq %r13; popq %r12; popq %rsi; popq %rdi; popq %rbx; popq %rbp
    ret
#elif defined(__x86_64__)
    .p2align 4
NAME:
    pushq %rbp; pushq %rbx; pushq %r12; pushq %r13; pushq %r14; pushq %r15
    subq $8, %rsp
    stmxcsr (%rsp)
    fnstcw 4(%rsp)
    movq %rsp, (%rdi)
    movq %rsi, %rsp
    ldmxcsr (%rsp)
    fldcw 4(%rsp)
    addq $8, %rsp
    popq %r15; popq %r14; popq %r13; popq %r12; popq %rbx; popq %rbp
    ret
#elif defined(__aarch64__)
    .p2align 2
NAME:
    sub sp, sp, #160
    stp x19, x20, [sp]
    stp x21, x22, [sp, #16]
    stp x23, x24, [sp, #32]
    stp x25, x26, [sp, #48]
    stp x27, x28, [sp, #64]
    stp x29, x30, [sp, #80]
    stp d8, d9, [sp, #96]
    stp d10, d11, [sp, #112]
    stp d12, d13, [sp, #128]
    stp d14, d15, [sp, #144]
    mov x9, sp
    str x9, [x0]
    mov sp, x1
    ldp x19, x20, [sp]
    ldp x21, x22, [sp, #16]
    ldp x23, x24, [sp, #32]
    ldp x25, x26, [sp, #48]
    ldp x27, x28, [sp, #64]
    ldp x29, x30, [sp, #80]
    ldp d8, d9, [sp, #96]
    ldp d10, d11, [sp, #112]
    ldp d12, d13, [sp, #128]
    ldp d14, d15, [sp, #144]
    add sp, sp, #160
    ret
#endif
#ifdef __ELF__
    .section .note.GNU-stack,"",%progbits
#endif
