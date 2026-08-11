.section ".text.boot"
.global _start
_start:
    // TODO: Clear the .bss section
    la t0,__bss_start
    la t1,__bss_stop
clear_loop:
    bge t0,t1,stackpointer
    sd zero,0(t0)
    addi t0,t0,8
    j clear_loop
    // TODO: Set up the stack pointer
stackpointer:
    la sp,_end
    tail start_kernel
