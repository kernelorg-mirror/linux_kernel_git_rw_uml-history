/* 
 * Copyright (C) 2000, 2001, 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

/* XXX FIXME : Ensure that SIGIO and SIGVTALRM can't happen immediately
 * after setting up syscall stack
 * block SIGVTALRM in any code that's under wait_for_stop
 */

#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/ptrace.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <asm/unistd.h>
#include <asm/page.h>
#include <asm/ptrace.h>
#include "user_util.h"
#include "kern_util.h"
#include "user.h"
#include "signal_kern.h"
#include "signal_user.h"
#include "frame.h"
#include "sigcontext.h"
#include "sysdep/ptrace.h"

/* XXX Bogus */
#define ERESTARTSYS	512
#define ERESTARTNOINTR	513
#define ERESTARTNOHAND	514

struct {
	int syscall;
	int pid;
	int result;
	struct timeval start;
	struct timeval end;
} syscall_record[1024];

int syscall_index = 0;

extern int timer_ready, timer_on;

void syscall_handler(int sig, struct sigcontext sc)
{
	struct sys_pt_regs *regs;
	long result;
	int index, syscall;

	unprotect_kernel_mem(1);
	timer_ready = 1;
	lock_syscall();
	if(syscall_index == 1024) syscall_index = 0;
	index = syscall_index;
	syscall_index++;
	unlock_syscall();
	regs = process_state(NULL);
	syscall = UM_SYSCALL_NR(regs);
	set_thread_sc(&sc);
	fill_in_regs(regs, &sc);
	UM_ORIG_SYSCALL(regs) = -ENOSYS;
	syscall_record[index].syscall = syscall;
	syscall_record[index].pid = current_pid();
	syscall_record[index].result = 0xdeadbeef;
	gettimeofday(&syscall_record[index].start, NULL);
	syscall_trace();
	result = execute_syscall(*regs);
	save_res(result, syscall, index);
	if((result == -ERESTARTNOHAND) || (result == -ERESTARTSYS) || 
	   (result == -ERESTARTNOINTR))
		do_signal(&result);
	UM_SET_SYSCALL_RETURN(regs, result);
	syscall_trace();
	syscall_record[index].result = result;
	gettimeofday(&syscall_record[index].end, NULL);
	ret_from_sys_call();

	block_signals();
	change_sig(SIGUSR1, 0);

	timer_ready = 0;
	set_user_mode(NULL, 1, 1);
	timer_on = 1;
}

int exit_kernel(int pid, void *task)
{
	struct sys_pt_regs *regs;

	if(!get_restore_state(task)) return(1);
	regs = process_state(task);
	if(ptrace_setregs(pid, regs) < 0)
		tracer_panic("Couldn't restore registers");
	return(1);
}

int do_syscall(void *task, int pid)
{
	struct sys_pt_regs *regs, proc_regs;
	int syscall;

	if(ptrace_getregs(pid, &proc_regs) < 0)
		tracer_panic("Couldn't read registers");

	syscall = UM_SYSCALL_NR(&proc_regs);
	if(syscall < 1) return(0);

	regs = process_state(task);
	UM_SYSCALL_NR(regs) = syscall;

	if((syscall != __NR_sigreturn) &&
	   ((unsigned long *) UM_IP(&proc_regs) >= &_stext) && 
	   ((unsigned long *) UM_IP(&proc_regs) <= &_etext))
		tracer_panic("I'm tracing myself and I can't get out");

	if(ptrace(PTRACE_POKEUSER, pid, UM_SYSCALL_NR_OFFSET, 
		  __NR_getpid) < 0)
		tracer_panic("do_syscall : Nullifying syscall failed, "
			     "errno = %d", errno);
	return(1);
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
