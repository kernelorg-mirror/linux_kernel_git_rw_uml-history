/* 
 * Licensed under the GPL
 */

#ifndef __SYS_PTRACE_PPC_H
#define __SYS_PTRACE_PPC_H

/* the following taken from <asm-ppc/ptrace.h> */

#ifdef CONFIG_PPC64
#define PPC_REG unsigned long /*long*/
#else
#define PPC_REG unsigned long
#endif
struct sys_pt_regs_s {
	PPC_REG gpr[32];
	PPC_REG nip;
	PPC_REG msr;
	PPC_REG orig_gpr3;	/* Used for restarting system calls */
	PPC_REG ctr;
	PPC_REG link;
	PPC_REG xer;
	PPC_REG ccr;
	PPC_REG mq;		/* 601 only (not used at present) */
				/* Used on APUS to hold IPL value. */
	PPC_REG trap;		/* Reason for being here */
	PPC_REG dar;		/* Fault registers */
	PPC_REG dsisr;
	PPC_REG result; 	/* Result of a system call */
};

struct sys_pt_regs {
	union {
		struct sys_pt_regs_s s;
		PPC_REG regs[sizeof(struct sys_pt_regs_s) / sizeof(PPC_REG)];
	} u;
};

#define EMPTY_REGS { { { { [ 0 ... 31 ] = 0 }, \
                     0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } } }

#define UM_SYSCALL_RET(r) ((r)->u.s.gpr[3])
#define UM_SP(r) ((r)->u.s.gpr[1])
#define UM_SYSCALL_NR(r) ((r)->u.s.gpr[3])
#define UM_SYSCALL_ARG1(r) ((r)->u.s.gpr[4])
#define UM_SYSCALL_ARG2(r) ((r)->u.s.gpr[5])
#define UM_SYSCALL_ARG3(r) ((r)->u.s.gpr[7])
#define UM_SYSCALL_ARG4(r) ((r)->u.s.gpr[8])
#define UM_SYSCALL_ARG5(r) ((r)->u.s.gpr[9])
#define UM_SYSCALL_ARG6(r) ((r)->u.s.gpr[10])

#define UM_SYSCALL_NR_OFFSET (PT_R3 * sizeof(PPC_REG))
#define UM_SP_OFFSET (PT_R1 * sizeof(PPC_REG))
#define UM_IP_OFFSET (PT_NIP * sizeof(PPC_REG))

#endif

/*
 * Overrides for Emacs so that we follow Linus's tabbing style.
 * Emacs will notice this stuff at the end of the file and automatically
 * adjust the settings for this buffer only.  This must remain at the end
 * of the file.
 * ---------------------------------------------------------------------------
 * Local variables:
 * c-file-style: "linux"
 * End:
 */
