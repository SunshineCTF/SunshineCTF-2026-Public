    .intel_syntax noprefix
    .global _start
    .text

_start:
    call  phase1
    call  phase2
    mov   rax, 60
    xor   rdi, rdi
    syscall

phase1:
    push  rsp
    mov   rsi, rsp
    mov   rdi, 1
    mov   rdx, 8
    mov   rax, 1
    syscall
    pop   rax
pivot:
    lea   rsi, [rsp-0x40]
    mov   rdi, 0
    mov   rdx, 0x18
    mov   rax, 0
    syscall
    ret

phase2:
    lea   rsi, [rsp-0x80]
    mov   rdi, 0
    mov   rdx, 0x400
    mov   rax, 0
    syscall
    ret
