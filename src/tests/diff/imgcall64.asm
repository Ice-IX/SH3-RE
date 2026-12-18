; imgcall64.asm - the x64 call of imgdrv.cpp (stage 3c X4: the image side's x64 column, run_diff_x64.py).
;
; void CallX64(void *fn, const unsigned __int64 *slots, unsigned __int64 n, unsigned __int64 *out)
;   calls fn with n argument slots (slots has at least 4 entries; the unused ones are 0): the first four in rcx / rdx /
;   r8 / r9 AND in xmm0..xmm3 with the same bits (so a float or double parameter at that position reads what an
;   integer or pointer one would: the Windows x64 convention takes each position from one of them by the callee's
;   type), the rest on the stack above the 32-byte home area.  out[0] = rax, out[1] = the 64 bits of xmm0.
.code
CallX64 PROC FRAME
        push    rbp
        .pushreg rbp
        push    rbx
        .pushreg rbx
        push    rsi
        .pushreg rsi
        push    rdi
        .pushreg rdi
        mov     rbp, rsp
        .setframe rbp, 0
        .endprolog
        mov     r10, rcx                ; fn
        mov     rsi, rdx                ; slots
        mov     rdi, r8                 ; n
        mov     rbx, r9                 ; out
        mov     rax, rdi
        cmp     rax, 4
        jae     sized
        mov     rax, 4
sized:
        shl     rax, 3
        add     rax, 15
        and     rax, -16
        sub     rsp, rax
        and     rsp, -16
        mov     rcx, 4
copy:
        cmp     rcx, rdi
        jae     copied
        mov     rax, [rsi + rcx * 8]
        mov     [rsp + rcx * 8], rax
        inc     rcx
        jmp     copy
copied:
        mov     rcx, [rsi]
        mov     rdx, [rsi + 8]
        mov     r8, [rsi + 16]
        mov     r9, [rsi + 24]
        movq    xmm0, rcx
        movq    xmm1, rdx
        movq    xmm2, r8
        movq    xmm3, r9
        call    r10
        mov     [rbx], rax
        movq    qword ptr [rbx + 8], xmm0
        mov     rsp, rbp
        pop     rdi
        pop     rsi
        pop     rbx
        pop     rbp
        ret
CallX64 ENDP
END
