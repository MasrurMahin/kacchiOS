.section .text
.global ctxsw
ctxsw:
    pushl %ebp
    pushl %ebx
    pushl %esi
    pushl %edi
    pushfl
    movl 24(%esp), %eax
    movl %esp, (%eax)
    movl 28(%esp), %esp
    popfl
    popl %edi
    popl %esi
    popl %ebx
    popl %ebp
    ret
