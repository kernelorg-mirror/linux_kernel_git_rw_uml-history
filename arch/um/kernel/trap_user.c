/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <stdio.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <sched.h>
#include <sys/ptrace.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <asm/page.h>
#include <asm/unistd.h>
#include <asm/ptrace.h>
#include "user_util.h"
#include "kern_util.h"
#include "user.h"
#include "sysdep/sigcontext.h"

static void signal_segv(int sig)
{
	write(2, "Seg fault in signals\n", strlen("Seg fault in signals\n"));
	stop();
}

int detach(int pid)
{
	return(ptrace(PTRACE_DETACH, pid, 0, SIGSTOP));
}

static int signal_tramp(void *arg)
{
	int (*proc)(void *);

	if(ptrace(PTRACE_TRACEME, 0, 0, 0) < 0)
		panic("ptrace PTRACE_TRACEME failed");
	signal(SIGUSR1, SIG_IGN);
	set_timers();
	set_cmdline("(idle thread)");
	proc = arg;
	return((*proc)(NULL));
}

static void signal_usr1(int sig)
{
}

struct {
	unsigned long address;
	int is_write;
	int pid;
} segfault_record[1024];

int segfault_index = 0;

struct {
	int pid;
	int signal;
	unsigned long addr;
	struct timeval time;
} signal_record[1024];

int signal_index = 0;
int nsignals = 0;

int signals(void *arg)
{
	struct init_thread init_info;
	void *task;
	int status, pid, sig, cont_type, tracing, op;
	int last_index, proc_id;

	init_info = *((struct init_thread *) arg);
	signal(SIGSEGV, signal_segv);
	signal(SIGUSR1, signal_usr1);
	register_pid(getpid(), 0);
	printk("signal thread pid = %d\n", getpid());
	clone(signal_tramp, init_info.sp, CLONE_FILES | SIGCHLD, init_info.proc);
	set_cmdline("(tracing thread)");
	while(1){
		if((pid = linux_wait(-1, &status, WUNTRACED)) <= 0){
			if(errno != ECHILD){
				printk("wait failed - errno = %d\n", errno);
			}
			continue;
		}
		nsignals++;
		if(WIFEXITED(status)) ;
#ifdef notdef
		{
			printk("Child %d exited with status %d\n", pid, WEXITSTATUS(status));
		}
#endif
		else if(WIFSIGNALED(status)){
			sig = WTERMSIG(status);
			if(sig != 9){
				printk("Child %d exited with signal %d\n", pid, sig);
			}
		}
		else if(WIFSTOPPED(status)){
			sig = WSTOPSIG(status);
			if(signal_index == 1024){
				signal_index = 0;
				last_index = 1023;
			}
			else last_index = signal_index - 1;
			if((sig == SIGPROF) && (signal_record[last_index].signal == SIGPROF) &&
			   (signal_record[last_index].pid == pid))
				signal_index = last_index;
			signal_record[signal_index].pid = pid;
			gettimeofday(&signal_record[signal_index].time, NULL);
			signal_record[signal_index].addr = 
				ptrace(PTRACE_PEEKUSER, pid, EIP * 4, 0);
			signal_record[signal_index++].signal = sig;
#ifdef __SMP__
			proc_id = pid_to_processor_id(pid);
			task = cpu_tasks[proc_id].task;
#else
			proc_id = 0;
			task = get_current_task();
#endif
			tracing = is_tracing(task);
			switch(sig){
			case SIGUSR1:
				sig = 0;
				if((op = do_proc_op(task, proc_id)) != OP_NONE){
					if((op == OP_EXEC) || (op == OP_SWITCH)) continue;
					else if(op == OP_TRACE_ON){
						tracing = exit_kernel(pid, task, &sig);
					}
					else if(op == OP_TRACE_OFF) tracing = 0;
				}
				else {
					printk("Detaching pid %d\n", pid);
					detach(pid);
					continue;
				}
				break;
			case SIGSTOP:
				continue;
			case SIGBUS:
			case SIGILL:
				panic("Unexpectedly got signal %d in signals", sig);
				break;
			case SIGTRAP:
				sig = 0;
				if(switching_modes(task)) tracing = 0;
				else {
					do_syscall(task, pid);
					continue;
				}
				break;
			case SIGUSR2:
				break;
			case SIGVTALRM:
				if(sigs_blocked(task)){
					extern int blocked_timers;
					blocked_timers++;
					if(tracing != 0) cont_type = PTRACE_SYSCALL;
					else cont_type = PTRACE_CONT;
					if(ptrace(cont_type, pid, 0, 0) < 0){
						panic("ptrace after alarm failed");
					}
					continue;
				}
				break;
			default:
				break;
			}
			set_tracing(task, tracing);
			if(tracing != 0) cont_type = PTRACE_SYSCALL;
			else cont_type = PTRACE_CONT;
			if(ptrace(cont_type, pid, 0, sig) != 0){
				panic("ptrace failed to continue process - errno = %d\n", errno);
			}
		}
	}
	return(0);
}

int nsegfaults = 0;

void segv_handler(int sig)
{
	struct sigcontext_struct *sc;
	int is_user, index;

	sc = (struct sigcontext_struct *) (&sig + 1);
	is_user = set_user_thread(NULL, 0, 0);
	if(is_user) fill_in_regs(process_state(NULL, NULL, NULL), (void *) sc);
	lock_trap();
	index = segfault_index++;
	if(segfault_index == 1024) segfault_index = 0;
	unlock_trap();
	nsegfaults++;
	segfault_record[index].address = SC_FAULT_ADDR(sc);
	segfault_record[index].pid = getpid();
	segfault_record[index].is_write = SC_FAULT_WRITE(sc);
	change_sig(SIGUSR1, 1);
	segv(SC_FAULT_ADDR(sc), sc->eip, SC_FAULT_WRITE(sc), is_user);
	change_sig(SIGUSR1, 0);
	set_user_thread(NULL, is_user, 0);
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
