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

unsigned long exec_regs[FRAME_SIZE];

#define PTRACE_FAULTINFO 10
#define PTRACE_SIGPENDING 11
#define PTRACE_MMAP 20
#define PTRACE_MUNMAP 21

struct faultinfo {
	unsigned long addr;
	int is_write;
};

static void handle_segv(int pid)
{
	struct faultinfo fault;
	int err;

	err = ptrace(PTRACE_FAULTINFO, pid, 0, &fault);
	if(err)
		panic("handle_segv - PTRACE_FAULTINFO failed, errno = %d\n",
		      errno);
	segv(fault.addr, 0, fault.is_write, 1, NULL);
}

static void handle_trap(int pid, struct uml_pt_regs *regs)
{
	int err, syscall_nr, status;

	err = ptrace_getregs(pid, regs->mode.skas);
	if(err)
		panic("handle_trap - couldn't read registers, errno = %d\n",
		      -err);

	syscall_nr = UPT_SYSCALL_NR(regs);
	if(syscall_nr < 1){
	        printk("Non-syscall SIGTRAP");
		return;
	}

	err = ptrace(PTRACE_POKEUSER, pid, PT_SYSCALL_NR_OFFSET, __NR_getpid);
	if(err < 0)
	        panic("handle_trap - nullifying syscall failed errno = %d", 
		      errno);

	err = ptrace(PTRACE_SYSCALL, pid, 0, 0);
	if(err < 0)
	        panic("handle_trap - continuing to end of syscall failed, "
		      "errno = %d\n", errno);

	err = waitpid(pid, &status, WUNTRACED);
	if((err < 0) || !WIFSTOPPED(status) || (WSTOPSIG(status) != SIGTRAP))
		panic("handle_trap - failed to wait at end of syscall, "
		      "errno = %d, status = %d\n", errno, status);

	regs->is_user = 1;
	handle_syscall(regs);
	
	err = ptrace_setregs(pid, regs->mode.skas);
	if(err)
		panic("handle_trap - couldn't set registers, errno = %d\n",
		      -err);
}

void userspace(int pid, struct uml_pt_regs *regs)
{
	int err, status;

	err = ptrace(PTRACE_SETREGS, pid, 0, regs->mode.skas);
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
		if(WIFSTOPPED(status)){
		  	switch(WSTOPSIG(status)){
			case SIGSEGV:
				handle_segv(pid);
				break;
			case SIGTRAP:
			        handle_trap(pid, regs);
				break;
			default:
			        printk("userspace - child stopped with signal "
				       "%d\n", WSTOPSIG(status));
			}
		}
		err = ptrace(PTRACE_SYSCALL, pid, 0, 0);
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

void start_idle_thread(void *stack, void *switch_buf_ptr, void **fork_buf_ptr)
{
	jmp_buf **switch_buf = switch_buf_ptr;

	*fork_buf_ptr = &initial_jmpbuf;
	if(setjmp(initial_jmpbuf) == 0)
		new_thread_proc((void *) stack, new_thread_handler);
	else
		remove_sigstack();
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
