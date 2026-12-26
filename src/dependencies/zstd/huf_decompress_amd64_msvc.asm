; Windows x64 MASM translation of lib/decompress/huf_decompress_amd64.S.
; Copyright (c) Meta Platforms, Inc. and affiliates. All rights reserved.
; Licensed under BSD-3-Clause or GPL-2.0-only. See third_party/zstd/LICENSE.

OPTION CASEMAP:NONE

_TEXT$huf SEGMENT ALIGN(64) 'CODE'
PUBLIC HUF_decompress4X1_usingDTable_internal_fast_asm_loop
PUBLIC HUF_decompress4X2_usingDTable_internal_fast_asm_loop

; RCX points to HUF_DecompressAsmArgs. Keep local stack offsets matching
; the original while recording the Windows unwind information here.
HUF_decompress4X1_usingDTable_internal_fast_asm_loop PROC FRAME
    ; Save all registers - even if they are callee saved for simplicity.
    push rax
    .ALLOCSTACK 8
    push rbx
    .PUSHREG rbx
    push rcx
    .ALLOCSTACK 8
    push rdx
    .ALLOCSTACK 8
    push rbp
    .PUSHREG rbp
    push rsi
    .PUSHREG rsi
    push rdi
    .PUSHREG rdi
    push r8
    .ALLOCSTACK 8
    push r9
    .ALLOCSTACK 8
    push r10
    .ALLOCSTACK 8
    push r11
    .ALLOCSTACK 8
    push r12
    .PUSHREG r12
    push r13
    .PUSHREG r13
    push r14
    .PUSHREG r14
    push r15
    .PUSHREG r15
    sub rsp, 8
    .ALLOCSTACK 8
    ; Read HUF_DecompressAsmArgs fields.
    mov rax, rcx
    mov r8, qword ptr [rax]
    mov r9, qword ptr [rax + 08h]
    mov r10, qword ptr [rax + 010h]
    mov r11, qword ptr [rax + 018h]
    mov rsi, qword ptr [rax + 020h]
    mov rbx, qword ptr [rax + 028h]
    mov rcx, qword ptr [rax + 030h]
    mov rdi, qword ptr [rax + 038h]
    mov rbp, qword ptr [rax + 040h]
    mov rdx, qword ptr [rax + 048h]
    mov r12, qword ptr [rax + 050h]
    mov r13, qword ptr [rax + 058h]
    mov r14, qword ptr [rax + 060h]
    push rax
    .ALLOCSTACK 8
    push qword ptr [rax + 068h]
    .ALLOCSTACK 8
    push qword ptr [rax + 070h]
    .ALLOCSTACK 8
    push r15
    .ALLOCSTACK 8
    sub rsp, 018h
    .ALLOCSTACK 018h
    .ENDPROLOG
L_4X1_compute_olimit:
    ; Computes how many iterations we can do safely
    ; %r15, %rax may be clobbered
    ; rbx, rdx must be saved
    ; op3 & ip0 mustn't be clobbered
    mov qword ptr [rsp], rbx
    mov qword ptr [rsp + 08h], rdx
    mov rax, qword ptr [rsp + 020h]
    sub rax, rdi
    ; r15 = (oend - op3) / 5
    mov rdx, -03333333333333333h
    mul rdx
    mov r15, rdx
    shr r15, 02h
    mov rax, r8
    mov rdx, qword ptr [rsp + 028h]
    sub rax, rdx
    mov rbx, rax
    ; rdx = (ip0 - ilowest) / 7
    mov rdx, 02492492492492493h
    mul rdx
    sub rbx, rdx
    shr rbx, 1
    add rdx, rbx
    shr rdx, 02h
    ; r15 = min(%rdx, %r15)
    cmp r15, rdx
    cmova r15, rdx
    ; r15 = r15 * 5
    lea r15, [r15 + 4*r15]
    ; olimit = op3 + r15
    add r15, rdi
    mov rdx, qword ptr [rsp + 08h]
    mov rbx, qword ptr [rsp]
    ; If (op3 + 20 > olimit)
    mov rax, rdi
    cmp r15, rax
    je L_4X1_exit
    ; If (ip1 < ip0) go to exit
    cmp r9, r8
    jb L_4X1_exit
    ; If (ip2 < ip1) go to exit
    cmp r10, r9
    jb L_4X1_exit
    ; If (ip3 < ip2) go to exit
    cmp r11, r10
    jb L_4X1_exit
    ; Reads top 11 bits from bits[n]
    ; Loads dt[bits[n]] into var[n]
    ; var[n] must contain the DTable entry computed with GET_NEXT_DELT
    ; Moves var[n] to %rax
    ; bits[n] <<= var[n] & 63
    ; op[n][idx] = %rax >> 8
    ; %ah is a way to access bits [8, 16) of %rax
    ; Assumes GET_NEXT_DELT has been called.
    ; Calls DECODE_FROM_DELT then GET_NEXT_DELT
    ; // ctz & nbBytes is stored in bits[n]
    ; // nbBits is stored in %rax
    ; ctz  = CTZ[bits[n]]
    ; nbBits  = ctz & 7
    ; nbBytes = ctz >> 3
    ; op[n]  += 5
    ; ip[n]  -= nbBytes
    ; // Note: x86-64 is little-endian ==> no bswap
    ; bits[n] = MEM_readST(ip[n]) | 1
    ; bits[n] <<= nbBits
    ; Store clobbered variables on the stack
    mov qword ptr [rsp + 018h], r15
    mov qword ptr [rsp], r9
    mov qword ptr [rsp + 08h], r10
    mov qword ptr [rsp + 010h], r11
    ; Call GET_NEXT_DELT for each stream
    mov r15, 035h
    shrx r15, rbp, r15
    movzx r15d, word ptr [r14 + 2*r15]
    mov r9, 035h
    shrx r9, rdx, r9
    movzx r9d, word ptr [r14 + 2*r9]
    mov r10, 035h
    shrx r10, r12, r10
    movzx r10d, word ptr [r14 + 2*r10]
    mov r11, 035h
    shrx r11, r13, r11
    movzx r11d, word ptr [r14 + 2*r11]
    ALIGN 64
L_4X1_loop_body:
    ; Decode 5 symbols in each of the 4 streams (20 total)
    ; Must have called GET_NEXT_DELT for each stream
    mov rax, r15
    shlx rbp, rbp, r15
    mov byte ptr [rsi], ah
    mov r15, 035h
    shrx r15, rbp, r15
    movzx r15d, word ptr [r14 + 2*r15]
    mov rax, r9
    shlx rdx, rdx, r9
    mov byte ptr [rbx], ah
    mov r9, 035h
    shrx r9, rdx, r9
    movzx r9d, word ptr [r14 + 2*r9]
    mov rax, r10
    shlx r12, r12, r10
    mov byte ptr [rcx], ah
    mov r10, 035h
    shrx r10, r12, r10
    movzx r10d, word ptr [r14 + 2*r10]
    mov rax, r11
    shlx r13, r13, r11
    mov byte ptr [rdi], ah
    mov r11, 035h
    shrx r11, r13, r11
    movzx r11d, word ptr [r14 + 2*r11]
    mov rax, r15
    shlx rbp, rbp, r15
    mov byte ptr [rsi + 01h], ah
    mov r15, 035h
    shrx r15, rbp, r15
    movzx r15d, word ptr [r14 + 2*r15]
    mov rax, r9
    shlx rdx, rdx, r9
    mov byte ptr [rbx + 01h], ah
    mov r9, 035h
    shrx r9, rdx, r9
    movzx r9d, word ptr [r14 + 2*r9]
    mov rax, r10
    shlx r12, r12, r10
    mov byte ptr [rcx + 01h], ah
    mov r10, 035h
    shrx r10, r12, r10
    movzx r10d, word ptr [r14 + 2*r10]
    mov rax, r11
    shlx r13, r13, r11
    mov byte ptr [rdi + 01h], ah
    mov r11, 035h
    shrx r11, r13, r11
    movzx r11d, word ptr [r14 + 2*r11]
    mov rax, r15
    shlx rbp, rbp, r15
    mov byte ptr [rsi + 02h], ah
    mov r15, 035h
    shrx r15, rbp, r15
    movzx r15d, word ptr [r14 + 2*r15]
    mov rax, r9
    shlx rdx, rdx, r9
    mov byte ptr [rbx + 02h], ah
    mov r9, 035h
    shrx r9, rdx, r9
    movzx r9d, word ptr [r14 + 2*r9]
    mov rax, r10
    shlx r12, r12, r10
    mov byte ptr [rcx + 02h], ah
    mov r10, 035h
    shrx r10, r12, r10
    movzx r10d, word ptr [r14 + 2*r10]
    mov rax, r11
    shlx r13, r13, r11
    mov byte ptr [rdi + 02h], ah
    mov r11, 035h
    shrx r11, r13, r11
    movzx r11d, word ptr [r14 + 2*r11]
    mov rax, r15
    shlx rbp, rbp, r15
    mov byte ptr [rsi + 03h], ah
    mov r15, 035h
    shrx r15, rbp, r15
    movzx r15d, word ptr [r14 + 2*r15]
    mov rax, r9
    shlx rdx, rdx, r9
    mov byte ptr [rbx + 03h], ah
    mov r9, 035h
    shrx r9, rdx, r9
    movzx r9d, word ptr [r14 + 2*r9]
    mov rax, r10
    shlx r12, r12, r10
    mov byte ptr [rcx + 03h], ah
    mov r10, 035h
    shrx r10, r12, r10
    movzx r10d, word ptr [r14 + 2*r10]
    mov rax, r11
    shlx r13, r13, r11
    mov byte ptr [rdi + 03h], ah
    mov r11, 035h
    shrx r11, r13, r11
    movzx r11d, word ptr [r14 + 2*r11]
    mov rax, r15
    shlx rbp, rbp, r15
    mov byte ptr [rsi + 04h], ah
    mov rax, r9
    shlx rdx, rdx, r9
    mov byte ptr [rbx + 04h], ah
    mov rax, r10
    shlx r12, r12, r10
    mov byte ptr [rcx + 04h], ah
    mov rax, r11
    shlx r13, r13, r11
    mov byte ptr [rdi + 04h], ah
    ; Load ip[1,2,3] from stack (var[] aliases them)
    ; ip[] is needed for RELOAD_BITS
    ; Each will be stored back to the stack after RELOAD
    mov r9, qword ptr [rsp]
    mov r10, qword ptr [rsp + 08h]
    mov r11, qword ptr [rsp + 010h]
    ; Reload each stream & fetch the next table entry
    ; to prepare for the next iteration
    bsf rbp, rbp
    mov rax, rbp
    and rax, 07h
    shr rbp, 03h
    lea rsi, [rsi + 05h]
    sub r8, rbp
    mov rbp, qword ptr [r8]
    or rbp, 01h
    shlx rbp, rbp, rax
    mov r15, 035h
    shrx r15, rbp, r15
    movzx r15d, word ptr [r14 + 2*r15]
    bsf rdx, rdx
    mov rax, rdx
    and rax, 07h
    shr rdx, 03h
    lea rbx, [rbx + 05h]
    sub r9, rdx
    mov rdx, qword ptr [r9]
    or rdx, 01h
    shlx rdx, rdx, rax
    mov qword ptr [rsp], r9
    mov r9, 035h
    shrx r9, rdx, r9
    movzx r9d, word ptr [r14 + 2*r9]
    bsf r12, r12
    mov rax, r12
    and rax, 07h
    shr r12, 03h
    lea rcx, [rcx + 05h]
    sub r10, r12
    mov r12, qword ptr [r10]
    or r12, 01h
    shlx r12, r12, rax
    mov qword ptr [rsp + 08h], r10
    mov r10, 035h
    shrx r10, r12, r10
    movzx r10d, word ptr [r14 + 2*r10]
    bsf r13, r13
    mov rax, r13
    and rax, 07h
    shr r13, 03h
    lea rdi, [rdi + 05h]
    sub r11, r13
    mov r13, qword ptr [r11]
    or r13, 01h
    shlx r13, r13, rax
    mov qword ptr [rsp + 010h], r11
    mov r11, 035h
    shrx r11, r13, r11
    movzx r11d, word ptr [r14 + 2*r11]
    ; If op3 < olimit: continue the loop
    cmp qword ptr [rsp + 018h], rdi
    ja L_4X1_loop_body
    ; Reload ip[1,2,3] from stack
    mov r9, qword ptr [rsp]
    mov r10, qword ptr [rsp + 08h]
    mov r11, qword ptr [rsp + 010h]
    ; Re-compute olimit
    jmp L_4X1_compute_olimit
L_4X1_exit:
    mov rax, qword ptr [rsp + 030h]
    ; Save ip / op / bits
    mov qword ptr [rax], r8
    mov qword ptr [rax + 08h], r9
    mov qword ptr [rax + 010h], r10
    mov qword ptr [rax + 018h], r11
    mov qword ptr [rax + 020h], rsi
    mov qword ptr [rax + 028h], rbx
    mov qword ptr [rax + 030h], rcx
    mov qword ptr [rax + 038h], rdi
    mov qword ptr [rax + 040h], rbp
    mov qword ptr [rax + 048h], rdx
    mov qword ptr [rax + 050h], r12
    mov qword ptr [rax + 058h], r13
    ; Release locals and restore registers.
    add rsp, 040h
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rbp
    pop rdx
    pop rcx
    pop rbx
    pop rax
    ret
HUF_decompress4X1_usingDTable_internal_fast_asm_loop ENDP

HUF_decompress4X2_usingDTable_internal_fast_asm_loop PROC FRAME
    ; Save all registers - even if they are callee saved for simplicity.
    push rax
    .ALLOCSTACK 8
    push rbx
    .PUSHREG rbx
    push rcx
    .ALLOCSTACK 8
    push rdx
    .ALLOCSTACK 8
    push rbp
    .PUSHREG rbp
    push rsi
    .PUSHREG rsi
    push rdi
    .PUSHREG rdi
    push r8
    .ALLOCSTACK 8
    push r9
    .ALLOCSTACK 8
    push r10
    .ALLOCSTACK 8
    push r11
    .ALLOCSTACK 8
    push r12
    .PUSHREG r12
    push r13
    .PUSHREG r13
    push r14
    .PUSHREG r14
    push r15
    .PUSHREG r15
    ; Read HUF_DecompressAsmArgs fields.
    mov rax, rcx
    mov r8, qword ptr [rax]
    mov r9, qword ptr [rax + 08h]
    mov r10, qword ptr [rax + 010h]
    mov r11, qword ptr [rax + 018h]
    mov rsi, qword ptr [rax + 020h]
    mov rbx, qword ptr [rax + 028h]
    mov rcx, qword ptr [rax + 030h]
    mov rdi, qword ptr [rax + 038h]
    mov rbp, qword ptr [rax + 040h]
    mov rdx, qword ptr [rax + 048h]
    mov r12, qword ptr [rax + 050h]
    mov r13, qword ptr [rax + 058h]
    mov r14, qword ptr [rax + 060h]
    push rax
    .ALLOCSTACK 8
    push rax
    .ALLOCSTACK 8
    push qword ptr [rax + 068h]
    .ALLOCSTACK 8
    mov rax, qword ptr [rax + 070h]
    push rax
    .ALLOCSTACK 8
    mov rax, rdi
    push rax
    .ALLOCSTACK 8
    mov rax, rcx
    push rax
    .ALLOCSTACK 8
    mov rax, rbx
    push rax
    .ALLOCSTACK 8
    ; Scratch space
    sub rsp, 08h
    .ALLOCSTACK 08h
    .ENDPROLOG
L_4X2_compute_olimit:
    ; Computes how many iterations we can do safely
    ; %r15, %rax may be clobbered
    ; rdx must be saved
    ; op[1,2,3,4] & ip0 mustn't be clobbered
    mov qword ptr [rsp], rdx
    ; We can consume up to 7 input bytes each iteration.
    mov rax, r8
    mov rdx, qword ptr [rsp + 028h]
    sub rax, rdx
    mov r15, rax
    ; rdx = rax / 7
    mov rdx, 02492492492492493h
    mul rdx
    sub r15, rdx
    shr r15, 1
    add rdx, r15
    shr rdx, 02h
    ; r15 = (ip0 - ilowest) / 7
    mov r15, rdx
    ; r15 = min(r15, min(oend0 - op0, oend1 - op1, oend2 - op2, oend3 - op3) / 10)
    mov rax, qword ptr [rsp + 08h]
    sub rax, rsi
    mov rdx, qword ptr [rsp + 010h]
    sub rdx, rbx
    cmp rdx, rax
    cmova rdx, rax
    mov rax, qword ptr [rsp + 018h]
    sub rax, rcx
    cmp rdx, rax
    cmova rdx, rax
    mov rax, qword ptr [rsp + 020h]
    sub rax, rdi
    cmp rdx, rax
    cmova rdx, rax
    mov rax, -03333333333333333h
    mul rdx
    shr rdx, 03h
    ; r15 = min(%rdx, %r15)
    cmp r15, rdx
    cmova r15, rdx
    ; olimit = op3 + 5 * r15
    mov rax, r15
    lea r15, [rdi + 4*rax]
    add r15, rax
    mov rdx, qword ptr [rsp]
    ; If (op3 + 10 > olimit)
    mov rax, rdi
    cmp r15, rax
    je L_4X2_exit
    ; If (ip1 < ip0) go to exit
    cmp r9, r8
    jb L_4X2_exit
    ; If (ip2 < ip1) go to exit
    cmp r10, r9
    jb L_4X2_exit
    ; If (ip3 < ip2) go to exit
    cmp r11, r10
    jb L_4X2_exit
    mov qword ptr [rsp + 030h], r15
    ALIGN 64
L_4X2_loop_body:
    ; We clobber r8, so store it on the stack
    mov qword ptr [rsp], r8
    ; Decode 5 symbols from each of the 4 streams (20 symbols total).
    mov rax, rbp
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rsi], r8w
    shlx rbp, rbp, r15
    add rsi, rax
    mov rax, rdx
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rbx], r8w
    shlx rdx, rdx, r15
    add rbx, rax
    mov rax, r12
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rcx], r8w
    shlx r12, r12, r15
    add rcx, rax
    mov rax, r13
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rdi], r8w
    shlx r13, r13, r15
    add rdi, rax
    mov rax, rbp
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rsi], r8w
    shlx rbp, rbp, r15
    add rsi, rax
    mov rax, rdx
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rbx], r8w
    shlx rdx, rdx, r15
    add rbx, rax
    mov rax, r12
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rcx], r8w
    shlx r12, r12, r15
    add rcx, rax
    mov rax, r13
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rdi], r8w
    shlx r13, r13, r15
    add rdi, rax
    mov rax, rbp
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rsi], r8w
    shlx rbp, rbp, r15
    add rsi, rax
    mov rax, rdx
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rbx], r8w
    shlx rdx, rdx, r15
    add rbx, rax
    mov rax, r12
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rcx], r8w
    shlx r12, r12, r15
    add rcx, rax
    mov rax, r13
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rdi], r8w
    shlx r13, r13, r15
    add rdi, rax
    mov rax, rbp
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rsi], r8w
    shlx rbp, rbp, r15
    add rsi, rax
    mov rax, rdx
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rbx], r8w
    shlx rdx, rdx, r15
    add rbx, rax
    mov rax, r12
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rcx], r8w
    shlx r12, r12, r15
    add rcx, rax
    mov rax, r13
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rdi], r8w
    shlx r13, r13, r15
    add rdi, rax
    mov rax, rbp
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rsi], r8w
    shlx rbp, rbp, r15
    add rsi, rax
    mov rax, rdx
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rbx], r8w
    shlx rdx, rdx, r15
    add rbx, rax
    mov rax, r12
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rcx], r8w
    shlx r12, r12, r15
    add rcx, rax
    mov rax, r13
    shr rax, 035h
    movzx r8d, word ptr [r14 + 4*rax]
    movzx r15d, byte ptr [r14 + 4*rax + 02h]
    movzx eax, byte ptr [r14 + 4*rax + 03h]
    mov word ptr [rdi], r8w
    shlx r13, r13, r15
    add rdi, rax
    ; Reload r8
    mov r8, qword ptr [rsp]
    bsf rbp, rbp
    mov rax, rbp
    shr rbp, 03h
    and rax, 07h
    sub r8, rbp
    mov rbp, qword ptr [r8]
    or rbp, 01h
    shlx rbp, rbp, rax
    bsf rdx, rdx
    mov rax, rdx
    shr rdx, 03h
    and rax, 07h
    sub r9, rdx
    mov rdx, qword ptr [r9]
    or rdx, 01h
    shlx rdx, rdx, rax
    bsf r12, r12
    mov rax, r12
    shr r12, 03h
    and rax, 07h
    sub r10, r12
    mov r12, qword ptr [r10]
    or r12, 01h
    shlx r12, r12, rax
    bsf r13, r13
    mov rax, r13
    shr r13, 03h
    and rax, 07h
    sub r11, r13
    mov r13, qword ptr [r11]
    or r13, 01h
    shlx r13, r13, rax
    cmp qword ptr [rsp + 030h], rdi
    ja L_4X2_loop_body
    jmp L_4X2_compute_olimit
L_4X2_exit:
    mov rax, qword ptr [rsp + 038h]
    ; Save ip / op / bits
    mov qword ptr [rax], r8
    mov qword ptr [rax + 08h], r9
    mov qword ptr [rax + 010h], r10
    mov qword ptr [rax + 018h], r11
    mov qword ptr [rax + 020h], rsi
    mov qword ptr [rax + 028h], rbx
    mov qword ptr [rax + 030h], rcx
    mov qword ptr [rax + 038h], rdi
    mov qword ptr [rax + 040h], rbp
    mov qword ptr [rax + 048h], rdx
    mov qword ptr [rax + 050h], r12
    mov qword ptr [rax + 058h], r13
    ; Release locals and restore registers.
    add rsp, 040h
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rbp
    pop rdx
    pop rcx
    pop rbx
    pop rax
    ret
HUF_decompress4X2_usingDTable_internal_fast_asm_loop ENDP

_TEXT$huf ENDS
END
