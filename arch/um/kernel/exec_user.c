/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <sched.h>
#include <sys/wait.h>
#include <sys/ptrace.h>
#include <asm/ptrace.h>
#include <signal.h>
#include "user_util.h"
#include "kern_util.h"
#include "user.h"

void finish_exec(int pid, unsigned long ip, unsigned long sp)
{
	if((ptrace(PTRACE_POKEUSER, pid, UM_SP_OFFSET, sp) < 0) ||
	   (ptrace(PTRACE_POKEUSER, pid, UM_IP_OFFSET, ip) < 0) ||
	   (ptrace(PTRACE_POKEUSER, pid, UM_ELF_ZERO_OFFSET, 0) < 0) ||
	   (ptrace(PTRACE_SYSCALL, pid, 0, 0) < 0))
		panic("Couldn't start execed proc");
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
