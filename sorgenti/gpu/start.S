	.arm
	.globl _start
_start:	mov r0, sp
	mov r1, #0
	ldr r2, =main
	ldr r3, =st
	bic sp, sp, #7
	bl __libc_init
	b .
	.data
	.balign 4
st:	.word ar, ar, ar
ar:	.word -1, 0
	.text
	.globl raise
raise:	bx lr		@ solo per le divisioni per zero di libgcc
	.section .note.GNU-stack,"",%progbits
