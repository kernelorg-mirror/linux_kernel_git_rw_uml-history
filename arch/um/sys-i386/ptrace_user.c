/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <stdio.h>
#include <errno.h>
#include <sys/ptrace.h>
#include <asm/ptrace.h>
#include <asm/user.h>
#include "sysdep/thread.h"
#include "user.h"

int ptrace_getregs(long pid, unsigned long *regs_out)
{
	return(ptrace(PTRACE_GETREGS, pid, 0, regs_out));
}

int ptrace_setregs(long pid, unsigned long *regs)
{
	return(ptrace(PTRACE_SETREGS, pid, 0, regs));
}

int ptrace_getfpregs(long pid, unsigned long *regs)
{
	return(ptrace(PTRACE_GETFPREGS, pid, 0, regs));
}

void arch_enter_kernel(void *task, int pid)
{
	struct user *dummy;
	unsigned long *debugregs = NULL;
	int nregs, i;

	dummy = NULL;
	nregs = sizeof(dummy->u_debugreg)/sizeof(dummy->u_debugreg[0]);
	debugregs = TASK_DEBUGREGS(task);
	for(i = 0; i < nregs; i++){
		debugregs[i] = ptrace(PTRACE_PEEKUSR, pid, 
				      &dummy->u_debugreg[i], 0);
	}
}

void arch_leave_kernel(void *task, int pid)
{
	struct user *dummy;
	unsigned long *debugregs = NULL;
	int nregs, i;

	dummy = NULL;
	nregs = sizeof(dummy->u_debugreg)/sizeof(dummy->u_debugreg[0]);
	debugregs = TASK_DEBUGREGS(task);
	for(i = 0; i < nregs; i++){
		if((i == 4) || (i == 5)) continue;
		if(ptrace(PTRACE_POKEUSR, pid, &dummy->u_debugreg[i],
			  debugregs[i]) < 0)
			printk("arch_leave_kernel - ptrace failed, "
			       "errno = %d\n", errno);
	}	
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
