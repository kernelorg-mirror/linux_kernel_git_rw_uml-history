/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <errno.h>
#include <asm/sigcontext.h>
#include <sys/ptrace.h>
#include <linux/ptrace.h>
#include "sysdep/ptrace.h"
#include "sysdep/ptrace_user.h"
#include "kern_util.h"
#include "user.h"

int copy_sc_from_user_skas(struct uml_pt_regs *regs, void *from_ptr, int pid)
{
  	struct sigcontext sc, *from = from_ptr;
	unsigned long fpregs[FP_FRAME_SIZE];
	int err;

	err = copy_from_user_proc(&sc, from, sizeof(sc));
	err |= copy_from_user_proc(fpregs, sc.fpstate, sizeof(fpregs));
	if(err)
		return(err);

	regs->mode.skas[GS] = sc.gs;
	regs->mode.skas[FS] = sc.fs;
	regs->mode.skas[ES] = sc.es;
	regs->mode.skas[DS] = sc.ds;
	regs->mode.skas[EDI] = sc.edi;
	regs->mode.skas[ESI] = sc.esi;
	regs->mode.skas[EBP] = sc.ebp;
	regs->mode.skas[UESP] = sc.esp;
	regs->mode.skas[EBX] = sc.ebx;
	regs->mode.skas[EDX] = sc.edx;
	regs->mode.skas[ECX] = sc.ecx;
	regs->mode.skas[EAX] = sc.eax;
	regs->mode.skas[EIP] = sc.eip;
	regs->mode.skas[CS] = sc.cs;
	regs->mode.skas[EFL] = sc.eflags;
	regs->mode.skas[UESP] = sc.esp_at_signal;
	regs->mode.skas[SS] = sc.ss;

	err = ptrace(PTRACE_SETFPREGS, pid, 0, fpregs);
	if(err < 0){
	  	printk("copy_sc_to_user - PTRACE_SETFPREGS failed, "
		       "errno = %d\n", errno);
		return(1);
	}

	return(0);
}

int copy_sc_to_user_skas(void *to_ptr, struct uml_pt_regs *regs, int pid)
{
  	struct sigcontext sc, *to = to_ptr;
	struct _fpstate *to_fp;
	unsigned long fpregs[FP_FRAME_SIZE];
	int err;

	sc.gs = regs->mode.skas[GS];
	sc.fs = regs->mode.skas[FS];
	sc.es = regs->mode.skas[ES];
	sc.ds = regs->mode.skas[DS];
	sc.edi = regs->mode.skas[EDI];
	sc.esi = regs->mode.skas[ESI];
	sc.ebp = regs->mode.skas[EBP];
	sc.esp = regs->mode.skas[UESP];
	sc.ebx = regs->mode.skas[EBX];
	sc.edx = regs->mode.skas[EDX];
	sc.ecx = regs->mode.skas[ECX];
	sc.eax = regs->mode.skas[EAX];
	sc.eip = regs->mode.skas[EIP];
	sc.cs = regs->mode.skas[CS];
	sc.eflags = regs->mode.skas[EFL];
	sc.esp_at_signal = regs->mode.skas[UESP];
	sc.ss = regs->mode.skas[SS];

	err = ptrace(PTRACE_GETFPREGS, pid, 0, fpregs);
	if(err < 0){
	  	printk("copy_sc_to_user - PTRACE_GETFPREGS failed, "
		       "errno = %d\n", errno);
		return(1);
	}
	to_fp = (struct _fpstate *)((unsigned long) to + sizeof(*to));
	sc.fpstate = to_fp;

	if(err)
	  	return(err);

	return(copy_to_user_proc(to, &sc, sizeof(sc)) ||
	       copy_to_user_proc(to_fp, fpregs, sizeof(fpregs)));
}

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
