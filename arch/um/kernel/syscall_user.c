/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

/* XXX FIXME : Ensure that SIGIO and SIGVTALRM can't happen immediately
 * after setting up syscall stack
 * SIGIO and SIGVTALRM should block SIGUSR2
 * block SIGVTALRM in any code that's under wait_for_stop
 */

#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <errno.h>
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
#include "sysdep/ptrace.h"

struct {
	int syscall;
	int pid;
	int result;
	struct timeval start;
	struct timeval end;
} syscall_record[1024];

int syscall_index = 0;

static void signal_deliverer(int altstack)
{
	void *task;
	unsigned long args[6], regs[17];
	long result;
	int syscall, again, have_result;

#ifdef __SMP__
	task = cpu_tasks[pid_to_processor_id(getpid())].task;
#else
	task = get_current_task();
#endif
	have_result = have_syscall_result(task, NULL, NULL);
	syscall = current_syscall(task, args, &again, &result);
	memcpy(regs, process_state(task, NULL, NULL), sizeof(regs));
	change_sig(SIGUSR1, 1);
	if(deliver_signals(task, altstack)) set_checking_sigs(task, 1);
	change_sig(SIGUSR1, 0);
	store_syscall(task, syscall, args[0], args[1], args[2], 
		      args[3], args[4], args[5]);
	if(have_result) set_syscall_result(task, result, again);
	memcpy(process_state(task, NULL, NULL), regs, sizeof(regs));
	set_user_thread(task, 1, 0);
}

void process_stack_handler(int sig)
{
	signal_deliverer(0);
}

int alt_stack_handler(void *arg)
{
	ptrace(PTRACE_TRACEME, 0, 0, 0);
	kill(getpid(), SIGSTOP);
	signal_deliverer(1);
	return(0);
}

void syscall_handler(int unused)
{
	struct sys_pt_regs *regs;
	unsigned long args[6];
	long result;
	int index, syscall, again;

	if(current_pid(NULL) == 1){
		set_sigstack(current_sigstack(NULL));
		set_handler(SIGSEGV, segv_handler, SA_ONSTACK, SIGVTALRM, 
			    SIGUSR1, SIGIO, -1);
		init_irq_signals(1);
	}
	set_signal_handler(SIGSEGV, segv_handler);
	kill(getpid(), SIGSTOP);
	if(checking_sigs()){
		set_checking_sigs(NULL, 0);
		do_signal(NULL, NULL, NULL);
		set_user_thread(NULL, 1, 1);
		printk("pid = %d\n", getpid());
		panic("Aggghhh!!!");
	}
	syscall_trace();
	lock_syscall();
	if(syscall_index == 1024) syscall_index = 0;
	index = syscall_index;
	syscall_index++;
	unlock_syscall();
	syscall = current_syscall(NULL, args, NULL, NULL);
	syscall_record[index].syscall = syscall;
	syscall_record[index].pid = current_pid(NULL);
	syscall_record[index].result = 0xdeadbeef;
	gettimeofday(&syscall_record[index].start, NULL);
	result = execute_syscall(syscall, args);
	again = 0;
	if((result == -ERESTARTNOHAND) || (result == -ERESTARTSYS) || 
	   (result == -ERESTARTNOINTR))
		do_signal(NULL, &result, &again);
	regs = process_state(NULL, NULL, NULL);
	UM_SYSCALL_RET(regs) = result;
	syscall_trace();
	syscall_record[index].result = UM_SYSCALL_RET(regs);
	gettimeofday(&syscall_record[index].end, NULL);
	ret_from_sys_call(NULL);
	set_syscall_result(NULL, UM_SYSCALL_RET(regs), again);
	if(have_signals(NULL, 0)) probe_stack(UM_SP(regs));
	set_user_thread(NULL, 1, 1);
}

struct timeval last_67_time;

int exit_kernel(int pid, void *task, int *signal_out)
{
	void *stack;
	struct sys_pt_regs *regs;
	unsigned long sp;
	long result;
	int tracing, finishing_syscall, again, n;

	tracing = 1;
	*signal_out = 0;
	again = 0;
	regs = process_state(task, NULL, NULL);
	finishing_syscall = have_syscall_result(task, &result, &again);
	if(finishing_syscall != 0)
		UM_SYSCALL_RET(regs) = result;
	if(restore_state(NULL)){
		if(UM_SYSCALL_RET(regs) == 67) 
			gettimeofday(&last_67_time, NULL);
		if(ptrace(PTRACE_SETREGS, pid, 0, regs) < 0)
			panic("Couldn't restore registers");
	}
	if(have_signals(task, 0)){
		*signal_out = SIGUSR2;
		tracing = 0;
	}
	else if(have_signals(task, 1)){
		regs = altstack_state(task, &stack, &n);
		if(ptrace(PTRACE_SETREGS, pid, 0, regs) < 0)
			panic("Couldn't set alternate stack state");
		sp = um_virt_to_phys(task, UM_SP(regs));
		memcpy((void *) sp, stack, n);
		tracing = 0;
	}
	else if(checking_sigs() || again){
		regs = syscall_state(task, &stack, &n);
		if(ptrace(PTRACE_SETREGS, pid, 0, regs) < 0)
			panic("Couldn't restart system call");
		memcpy((void *) UM_SP(regs), stack, n);
		tracing = 0;
	}
	return(tracing);
}

int do_syscall(void *task, int pid)
{
	void *stack;
	struct sys_pt_regs *regs, proc_regs;
	int syscall, n;

	if(ptrace(PTRACE_GETREGS, pid, 0, &proc_regs) < 0)
		panic("Couldn't read registers");

	syscall = UM_SYSCALL_NR(&proc_regs);
	if(syscall < 1) return(0);
	regs = process_state(task, NULL, NULL);
	*regs = proc_regs;
	if(syscall == __NR_sigreturn){
		if(ptrace(PTRACE_SYSCALL, pid, 0, 0) < 0)
			panic("do_syscall : Couldn't continue past "
			      "sigreturn call");
		wait_for_stop(pid, SIGTRAP, PTRACE_CONT);
		if(ptrace(PTRACE_SYSCALL, pid, 0, 0) < 0)
			panic("do_syscall : Couldn't continue past "
			      "sigreturn return");
		return(0);
	}
	store_syscall(task, syscall, UM_SYSCALL_ARG1(regs), 
		      UM_SYSCALL_ARG2(regs), UM_SYSCALL_ARG3(regs), 
		      UM_SYSCALL_ARG4(regs), UM_SYSCALL_ARG5(regs), 
		      UM_SYSCALL_ARG6(regs));
	set_tracing(task, 0);
	regs = syscall_state(task, &stack, &n);
	if(ptrace(PTRACE_SETREGS, pid, 0, regs) < 0)
		panic("Couldn't set system call state");
	memcpy((void *) UM_SP(regs), stack, n);

	if((ptrace(PTRACE_POKEUSER, pid, UM_SYSCALL_NR_OFFSET, 
		   __NR_getpid) < 0) ||
	   (ptrace(PTRACE_CONT, pid, 0, 0) < 0)){
		printk("Failed to change syscall number to __NR_getpid\n");
		if(errno == EIO){
			printk("You probably didn't apply the ptrace patch "
			       "to your hosting kernel\n");
		}
		else printk("errno = %d\n", errno);
		panic("do_syscall : Couldn't force getpid");
	}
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
