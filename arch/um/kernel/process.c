/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <stdio.h>
#include <unistd.h>
#include <signal.h>
#include <sched.h>
#include <errno.h>
#include <string.h>
#include <stdarg.h>
#include <sys/time.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <asm/ptrace.h>
#include <asm/sigcontext.h>
#include "user_util.h"
#include "kern_util.h"
#include "user.h"
#include "sysdep/ptrace.h"

void stop_pid(int pid)
{
	kill(pid, SIGSTOP);
}

void kill_pid(int pid)
{
	kill(pid, SIGKILL);
}

void trap_pid(int pid)
{
	kill(pid, SIGTRAP);
}

void usr1_pid(int pid)
{
	kill(pid, SIGUSR1);
}

void cont_pid(int pid)
{
	kill(pid, SIGCONT);
}

void signal_handler(void *task, unsigned long h, int sig)
{
	void (*handler)(int, struct sigcontext);
	struct sigcontext sc;
	void *regs;
	unsigned long cr2;
	int err;

	regs = process_state(task, &cr2, &err);
	fill_in_sigcontext(&sc, regs, cr2, err);
	handler = (void (*)(int, struct sigcontext)) h;
	set_user_thread(task, 1, 0, 1);
	(*handler)(sig, sc);
	set_user_thread(task, 0, 0, 1);
}

void set_sigstack(void *sig_stack)
{
	stack_t stack;

	stack.ss_sp = (__ptr_t) sig_stack;
	stack.ss_flags = 0;
	stack.ss_size = 2 * page_size() - sizeof(void *);
	if(sigaltstack(&stack, NULL) != 0)
		panic("sigaltstack failed");
}

void set_handler(int sig, void (*handler)(int), int flags, ...)
{
	struct sigaction action;
	va_list ap;
	int mask;

	va_start(ap, flags);
	action.sa_handler = handler;
	sigemptyset(&action.sa_mask);
	while((mask = va_arg(ap, int)) != -1){
		sigaddset(&action.sa_mask, mask);
	}
	action.sa_flags = flags;
	action.sa_restorer = NULL;
	if(sigaction(sig, &action, NULL) < 0)
		panic("sigaction failed");
}

static int trampoline(void *sig_stack)
{
	block_signals();
	set_sigstack(sig_stack);
	set_handler(SIGSEGV, segv_handler, SA_ONSTACK, SIGVTALRM, SIGUSR1, 
		    SIGALRM, SIGIO, -1);
	set_handler(SIGTRAP, sig_handler, SA_ONSTACK, SIGVTALRM, SIGUSR1, 
		    SIGALRM, SIGIO, -1);
	set_handler(SIGFPE, sig_handler, SA_ONSTACK, SIGVTALRM, SIGUSR1, 
		    SIGALRM, SIGIO, -1);
	set_handler(SIGUSR2, process_stack_handler, SA_NODEFER, SIGUSR1, -1);
	set_handler(SIGUSR1, finish_fork_handler, SA_ONSTACK, -1);
	set_timers(1);
	init_irq_signals(1);
	if(ptrace(PTRACE_TRACEME, 0, 0, 0) < 0)
		panic("ptrace PTRACE_TRACEME failed");
	set_cmdline(current_cmd());
  
	kill(getpid(), SIGSTOP);
	return(0);
}

int start_fork_tramp(struct sys_pt_regs *saved_regs, unsigned long sig_stack,
		     unsigned long temp_stack)
{
	unsigned long sp;
	int new_pid;

	/* The trampoline will run on the temporary stack */
	sp = stack_sp(temp_stack);

	/* Start the process and wait for it to stop itself */
	new_pid = clone(trampoline, (void *) sp, CLONE_FILES | SIGCHLD, 
			(void *) sig_stack);
	if(new_pid < 0) return(-errno);
	wait_for_stop(new_pid, SIGSTOP, PTRACE_CONT);

	/* Set the child return value to 0 */
	if(saved_regs != NULL) UM_SYSCALL_RET(saved_regs) = 0;

	return(new_pid);
}

void trace_myself(void)
{
	if(ptrace(PTRACE_TRACEME, 0, 0, 0) < 0)
		panic("ptrace failed in trace_myself");
}

void usr1_and_wait(int pid)
{
	sigset_t new_mask, old_mask;

	sigemptyset(&new_mask); 
	sigaddset(&new_mask, SIGUSR1);
	sigprocmask(SIG_BLOCK, &new_mask, &old_mask);
	usr1_pid(pid);
	sigsuspend(&old_mask);
	sigprocmask(SIG_SETMASK, &old_mask, NULL);
}

void (*set_signal_handler(int sig, void (*new_handler)(int)))(int)
{
	struct sigaction action;
	void (*old_handler)(int);

	sigaction(sig, NULL, &action);
	old_handler = action.sa_handler;
	action.sa_handler = new_handler;
	sigaction(sig, &action, NULL);
	return(old_handler);
}

void continue_fork(void *task, int pid, struct sys_pt_regs *regs)
{
	if(ptrace(PTRACE_CONT, pid, 0, SIGUSR1) < 0)
		panic("Couldn't continue forked process");
	wait_for_stop(pid, SIGSTOP, PTRACE_CONT);
	if(ptrace(PTRACE_SETREGS, pid, 0, regs) < 0)
		panic("Couldn't restore registers");
}

int setup_altstack(unsigned long stack, int stack_size)
{
	struct sys_pt_regs *regs;
	unsigned long sp;
	int pid;

	sp = stack + stack_size - sizeof(void *);
	pid = clone(alt_stack_handler, (void *) sp, 
		    CLONE_VM | CLONE_FILES | SIGCHLD, NULL);
	if(pid < 0) return(-errno);
	wait_for_stop(pid, SIGSTOP, PTRACE_CONT);
	regs = altstack_state(NULL, NULL, NULL);
	if(ptrace(PTRACE_GETREGS, pid, 0, regs) < 0)
		panic("Couldn't get altstack state");
	save_altstack(NULL, UM_SP(regs));
	kill(pid, SIGKILL);
	if(waitpid(pid, NULL, WNOHANG) < 0) 
		printk("setup_altstack : waitpid failed, errno = %d\n",
		       errno);
	return(0);
}

void change_sig(int signal, int on)
{
	sigset_t sigset;

	sigemptyset(&sigset);
	sigaddset(&sigset, signal);
	sigprocmask(on ? SIG_UNBLOCK : SIG_BLOCK, &sigset, NULL);
}

void *last_brk;

void *update_brk(void)
{
	void *current_brk;
	int len, off;

	current_brk = sbrk(0);
	if(current_brk == last_brk) return(current_brk);
	off = last_brk - brk_start;
	if(lseek(brk_fd, off, SEEK_SET) != off){
		panic("update_brk : lseek failed - errno = %d", errno);
	}
	len = current_brk - last_brk;
	if(write(brk_fd, last_brk, len) != len){
		panic("update_brk : write failed - errno = %d", errno);
	}
	last_brk = current_brk;
	return(current_brk);
}

void check_brk(void *process_brk)
{
	if(last_brk == process_brk) return;
	if(mmap(process_brk, last_brk - process_brk,
		PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED,
		brk_fd, process_brk - brk_start) != process_brk){
		panic("check_brk : mmap failed - errno = %d", errno);
	}
}

int get_one_stack(char **stack_out, struct sys_pt_regs *regs_out)
{
	void *stack;
	unsigned long sp;
	int pid, n;

	if((stack = mmap(NULL, page_size(), 
			 PROT_READ | PROT_WRITE | PROT_EXEC,
			 MAP_PRIVATE | MAP_ANONYMOUS, -1, 0)) == MAP_FAILED){
		perror("setup_kernel_stack : couldn't mmap stack");
		exit(1);		
	}
	sp = stack_sp((unsigned long) stack);
	pid = clone(syscall_handler, (void *) sp, SIGCHLD, NULL);
	if(pid < 0){
		perror("setup_kernel_stack : couldn't start thread");
		exit(1);
	}
	if(ptrace(PTRACE_ATTACH, pid, 0, 0) < 0){
		perror("setup_kernel_stack : couldn't attach to child");
		exit(1);
	}
	wait_for_stop(pid, SIGSTOP, PTRACE_CONT);
	ptrace(PTRACE_CONT, pid, 0, 0);
	wait_for_stop(pid, SIGSTOP, PTRACE_CONT);
	if(ptrace(PTRACE_GETREGS, pid, 0, regs_out) < 0){
		perror("setup_kernel_stack : couldn't get registers");
		exit(1);
	}
	sp = regs_out->regs[UESP];
	sp &= ~sizeof(unsigned long);
	while(sp < (unsigned long) stack + page_size()){
		*((unsigned long *) sp) = ptrace(PTRACE_PEEKDATA, pid, 
						  (void *) sp, NULL);
		sp += sizeof(unsigned long);
	}
	ptrace(PTRACE_KILL, pid, 0, 0);
	waitpid(pid, NULL, 0);
	n = page_size() - (regs_out->regs[UESP] & ~page_mask());
	*stack_out = stack;
	
	return(n);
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
