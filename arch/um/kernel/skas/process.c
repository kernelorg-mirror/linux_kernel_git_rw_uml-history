/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <stdlib.h>
#include <errno.h>
#include <signal.h>
#include <setjmp.h>
#include <sys/wait.h>
#include <sys/ptrace.h>
#include <asm/unistd.h>
#include "ptrace_user.h"
#include "sysdep/ptrace.h"
#include "kern_util.h"
#include "user.h"
#include "skas.h"
#include "skas_ptrace.h"
#include "sysdep/sigcontext.h"

unsigned long exec_regs[FRAME_SIZE];

static void handle_segv(int pid)
{
	struct ptrace_faultinfo fault;
	int err;

	err = ptrace(PTRACE_FAULTINFO, pid, 0, &fault);
	if(err)
		panic("handle_segv - PTRACE_FAULTINFO failed, errno = %d\n",
		      errno);
	segv(fault.addr, 0, FAULT_WRITE(fault.is_write), 1, NULL);
}

static void handle_trap(int pid, struct uml_pt_regs *regs)
{
	int err, syscall_nr, status;

	syscall_nr = PT_SYSCALL_NR(regs->mode.skas.regs);
	if(syscall_nr < 1){
		relay_signal(SIGTRAP, regs);
		return;
	}
	UPT_SYSCALL_NR(regs) = syscall_nr;

	err = ptrace(PTRACE_POKEUSER, pid, PT_SYSCALL_NR_OFFSET, __NR_getpid);
	if(err < 0)
	        panic("handle_trap - nullifying syscall failed errno = %d\n", 
		      errno);

	err = ptrace(PTRACE_SYSCALL, pid, 0, 0);
	if(err < 0)
	        panic("handle_trap - continuing to end of syscall failed, "
		      "errno = %d\n", errno);

	err = waitpid(pid, &status, WUNTRACED);
	if((err < 0) || !WIFSTOPPED(status) || (WSTOPSIG(status) != SIGTRAP))
		panic("handle_trap - failed to wait at end of syscall, "
		      "errno = %d, status = %d\n", errno, status);

	handle_syscall(regs);
}

void userspace(int pid, struct uml_pt_regs *regs)
{
	int err, status, op;

	err = ptrace(PTRACE_SETREGS, pid, 0, regs->mode.skas.regs);
	if(err)
		panic("userspace - PTRACE_SETREGS failed, errno = %d\n", 
		       errno);
		
	err = ptrace(PTRACE_SYSCALL, pid, 0, 0);
	if(err)
		panic("userspace - PTRACE_SYSCALL failed, errno = %d\n", 
		       errno);
	while(1){
		err = waitpid(pid, &status, WUNTRACED);
		if(err < 0)
			panic("userspace - waitpid failed, errno = %d\n", 
			      errno);

		regs->is_user = 1;
		err = ptrace_getregs(pid, regs->mode.skas.regs);
		if(err)
			panic("userspace - couldn't read registers, "
			      "errno = %d\n", -err);

		if(WIFSTOPPED(status)){
		  	switch(WSTOPSIG(status)){
			case SIGSEGV:
				handle_segv(pid);
				break;
			case SIGTRAP:
			        handle_trap(pid, regs);
				break;
			case SIGIO:
			case SIGVTALRM:
				user_signal(WSTOPSIG(status), regs);
				break;
			default:
			        printk("userspace - child stopped with signal "
				       "%d\n", WSTOPSIG(status));
			}
			interrupt_end();
		}

		pid = external_pid(NULL);
		err = ptrace_setregs(pid, regs->mode.skas.regs);
		if(err)
			panic("userspace - couldn't set registers, "
			      "errno = %d\n", -err);

		op = singlestepping_skas() ? PTRACE_SINGLESTEP : 
			PTRACE_SYSCALL;
		err = ptrace(op, pid, 0, 0);
		if(err)
			panic("userspace - PTRACE_SYSCALL failed, "
			      "errno = %d\n", errno);
	}
}

void new_thread(void *stack, void **switch_buf_ptr, void **fork_buf_ptr,
		void (*handler)(int))
{
	jmp_buf switch_buf, fork_buf;

	*switch_buf_ptr = &switch_buf;
	*fork_buf_ptr = &fork_buf;

	if(setjmp(fork_buf) == 0)
		new_thread_proc(stack, handler);

	remove_sigstack();
}

void thread_wait(void *sw, void *fb)
{
	jmp_buf buf, **switch_buf = sw, *fork_buf;

	*switch_buf = &buf;
	fork_buf = fb;
	if(setjmp(buf) == 0)
		longjmp(*fork_buf, 1);
}

void switch_threads(void *me, void *next)
{
	jmp_buf my_buf, **me_ptr = me, *next_buf = next;

	*me_ptr = &my_buf;
	if(setjmp(my_buf) == 0)
		longjmp(*next_buf, 1);
}

static jmp_buf initial_jmpbuf;

/* XXX Make these percpu */
static void (*cb_proc)(void *arg);
static void *cb_arg;
static jmp_buf *cb_back;

int start_idle_thread(void *stack, void *switch_buf_ptr, void **fork_buf_ptr)
{
	jmp_buf **switch_buf = switch_buf_ptr;
	int n;

	*fork_buf_ptr = &initial_jmpbuf;
	n = setjmp(initial_jmpbuf);
	if(n == 0)
		new_thread_proc((void *) stack, new_thread_handler);
	else if(n == 1)
		remove_sigstack();
	else if(n == 2){
		(*cb_proc)(cb_arg);
		longjmp(*cb_back, 1);
	}
	else if(n == 3)
		return(0);
	else if(n == 4)
		return(1);
	longjmp(**switch_buf, 1);
}

void remove_sigstack(void)
{
	stack_t stack = ((stack_t) { ss_flags : SS_DISABLE,
				     ss_sp :	NULL,
				     ss_size :	0 });

	if(sigaltstack(&stack, NULL) != 0)
		panic("disabling signal stack failed, errno = %d\n", errno);
}

void initial_thread_cb_skas(void (*proc)(void *), void *arg)
{
	jmp_buf here;

	cb_proc = proc;
	cb_arg = arg;
	cb_back = &here;
	if(setjmp(here) == 0)
		longjmp(initial_jmpbuf, 2);
	
}

void halt_skas(void)
{
	longjmp(initial_jmpbuf, 3);
}

void reboot_skas(void)
{
	longjmp(initial_jmpbuf, 4);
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
