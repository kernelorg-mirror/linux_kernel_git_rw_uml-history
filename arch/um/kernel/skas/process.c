/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <stdlib.h>
#include <errno.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/ptrace.h>
#include <asm/unistd.h>
#include "ptrace_user.h"
#include "sysdep/ptrace.h"
#include "user.h"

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
	int err, syscall, status;

	err = ptrace_getregs(pid, regs->regs);
	if(err)
		panic("handle_trap - couldn't read registers, errno = %d\n",
		      -err);

	syscall = UPT_SYSCALL_NR(regs);
	if(syscall < 1){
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
	syscall(regs);
	
	err = ptrace_setregs(pid, regs->regs);
	if(err)
		panic("handle_trap - couldn't set registers, errno = %d\n",
		      -err);
}

void userspace(int pid, struct uml_pt_regs *regs)
{
	int err, status;

	err = ptrace(PTRACE_SETREGS, pid, 0, regs->regs);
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
