/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <stdio.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <sched.h>
#include <fcntl.h>
#include <sys/ptrace.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <asm/page.h>
#include <asm/unistd.h>
#include <asm/ptrace.h>
#include "user_util.h"
#include "kern_util.h"
#include "user.h"
#include "sysdep/sigcontext.h"
#include "ptproxy.h"

static void signal_segv(int sig)
{
	write(2, "Seg fault in signals\n", strlen("Seg fault in signals\n"));
	stop();
}

int detach(int pid)
{
	return(ptrace(PTRACE_DETACH, pid, 0, SIGSTOP));
}

int debug = 0;

static int signal_tramp(void *arg)
{
	int (*proc)(void *);

	if(ptrace(PTRACE_TRACEME, 0, 0, 0) < 0)
		panic("ptrace PTRACE_TRACEME failed");
	signal(SIGUSR1, SIG_IGN);
	set_timers(0);
	set_cmdline("(idle thread)");
	set_extern_pid(0, getpid());
	proc = arg;
	return((*proc)(NULL));
}

static int start_debugger(int *xterm_pid)
{
	int master, slave, child;
	char dev[] = "/dev/ptyXX";
	char title[sizeof("Kernel debugger\0")], flag[sizeof("Sxxnn\0")], c;

	master = getmaster(dev, 0);
	sprintf(flag, "-S%c%c%d", dev[strlen("/dev/pty")], 
		dev[strlen("/dev/ptyX")], master);
	strcpy(title, "UML kernel debugger");
	if((child = fork()) == 0){
		execlp("xterm", "xterm", flag, "-T", title, NULL);
		printk("start_debugger : exec of xterm failed, errno = %d\n", 
		       errno);
		exit(1);
	}
	if(child < 0){
		printk("start_debugger : fork for xterm failed, errno = %d\n", 
		       errno);
		return(-1);
	}
	*xterm_pid = child;
	dev[strlen("/dev/")] = 't';
	slave = open(dev, O_RDWR);
	if(slave == -1){
	  printk("start_debugger : open of slave failed, errno = %d\n", errno);
	  return(-1);
	}
	if((child = fork()) == 0){
	        if(setsid() < 0) perror("setsid");
		if(ptrace(PTRACE_TRACEME, 0, 0, 0) < 0){
			printk("start_debugger :  PTRACE_TRACEME failed, "
			       "errno = %d\n", errno);
			exit(1);
		}
		if((dup2(slave, 0) < 0) || (dup2(slave, 1) < 0) || 
		   (dup2(slave, 2) < 0)){
			printk("start_debugger : dup2 failed, errno = %d\n",
			       errno);
			exit(1);
		}
		if(ioctl(0, TIOCSCTTY, 0) < 0)
			printk("start_debugger : TIOCSCTTY failed, errno = %d",
			       errno);
		while((read(0, &c, sizeof(c)) == sizeof(c)) && (c != '\n')) ;
		if(debug){
			write(master, "att 1\n", strlen("att 1\n"));
			write(master, "b start_kernel\n",
			      strlen("b start_kernel\n"));
			write(master, "c\n", strlen("c\n"));
		}
		if(tcsetpgrp (0, getpid()) < 0)
			printk("start_debugger : tcsetpgrp failed, errno = %d",
			       errno);
		execlp("gdb", "gdb", "linux", NULL);
		printk("start_debugger : exec of gdb failed, errno = %d\n", 
		       errno);
	}
	if(child < 0){
		printk("start_debugger : fork for gdb failed, errno = %d\n", 
		       errno);
		return(-1);
	}
	return(child);
}

#ifdef __SMP__
#error need to make these arrays
#endif

int xterm_pid = -1;
int debugger_pid = -1;

static void signal_usr1(int sig)
{
	if(debugger_pid == -1){
		debugger_pid = start_debugger(&xterm_pid);
		init_proxy(debugger_pid, 0, 0);
	}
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
int debug_trace = 0;
extern int io_nsignals, io_count, intr_count;

int signals(int (*init_proc)(void *), void *sp)
{
	void *task = NULL;
	int status, pid = 0, sig, cont_type, tracing = 0, op;
	int last_index, proc_id;

	signal(SIGSEGV, signal_segv);
	signal(SIGUSR1, signal_usr1);
	printk("tracing thread pid = %d\n", getpid());
	pid = clone(signal_tramp, sp, CLONE_FILES | SIGCHLD, init_proc);
	if(debug){
		debugger_pid = start_debugger(&xterm_pid);
		status = wait_for_stop(pid, SIGSTOP, PTRACE_CONT);
		init_proxy(debugger_pid, 1, status);
	}
	set_cmdline("(tracing thread)");
	if(debug_trace){
		printk("Tracing thread pausing to be attached\n");
		stop();
	}
	while(1){
		if((pid = linux_wait(-1, &status, WUNTRACED)) <= 0){
			if(errno != ECHILD){
				printk("wait failed - errno = %d\n", errno);
			}
			continue;
		}
		if(pid == debugger_pid){
			if(WIFEXITED(status) || WIFSIGNALED(status)){
				kill(xterm_pid, SIGKILL);
				xterm_pid = -1;
				debugger_pid = -1;
			}
			sig = WSTOPSIG(status);
			if(sig != SIGTRAP){
				if(signal_index == 1024){
					signal_index = 0;
					last_index = 1023;
				}
				else last_index = signal_index - 1;
				signal_record[signal_index].pid = pid;
				gettimeofday(&signal_record[signal_index].time,
					     NULL);
				signal_record[signal_index].addr = 
					ptrace(PTRACE_PEEKUSER, pid, EIP * 4, 
					       0);
				signal_record[signal_index++].signal = sig;
			}
			debugger_proxy(status, current_external_pid());
			continue;
		}
		nsignals++;
		if(WIFEXITED(status)) ;
#ifdef notdef
		{
			printk("Child %d exited with status %d\n", pid, 
			       WEXITSTATUS(status));
		}
#endif
		else if(WIFSIGNALED(status)){
			sig = WTERMSIG(status);
			if(sig != 9){
				printk("Child %d exited with signal %d\n", pid,
				       sig);
			}
		}
		else if(WIFSTOPPED(status)){
			sig = WSTOPSIG(status);
			if(signal_index == 1024){
				signal_index = 0;
				last_index = 1023;
			}
			else last_index = signal_index - 1;
			if(((sig == SIGPROF) || (sig == SIGVTALRM) || 
			    (sig == SIGALRM)) &&
			   (signal_record[last_index].signal == sig) &&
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
				op = do_proc_op(task, proc_id);
				switch(op){
				case OP_EXEC:
				case OP_SWITCH:
					continue;
				case OP_TRACE_ON:
					tracing = exit_kernel(pid, task, &sig);
					break;
				case OP_TRACE_OFF:
					tracing = 0;
					break;
				case OP_REBOOT:
					ptrace(PTRACE_KILL, pid, 0, 0);
					if(debugger_pid != -1) 
						kill(debugger_pid, SIGKILL);
					return(1);
				case OP_HALT:
					ptrace(PTRACE_KILL, pid, 0, 0);
					if(debugger_pid != -1) 
						kill(debugger_pid, SIGKILL);
					return(0);
				case OP_NONE:
					printk("Detaching pid %d\n", pid);
					detach(pid);
					continue;
				default:
					break;
				}
				break;
			case SIGSTOP:
				if(debugger_pid != -1)
					child_proxy(pid, status);
				continue;
			case SIGBUS:
			case SIGILL:
				panic("Unexpectedly got signal %d in signals",
				      sig);
				break;
			case SIGTRAP:
				sig = 0;
				if(switching_modes(task)) tracing = 0;
				else {
					if(!do_syscall(task, pid)){
						child_proxy(pid, status);
					}
					continue;
				}
				break;
			case SIGIO:
			case SIGALRM:
			case SIGVTALRM:
			case SIGINT:
				if(debugger_pid != -1){
					child_proxy(pid, status);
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
				panic("ptrace failed to continue process - "
				      "errno = %d\n", errno);
			}
		}
	}
	return(0);
}

int nsegfaults = 0;

void segv_handler(int sig)
{
	struct sigcontext_struct *sc;
	unsigned long new_ip;
	int is_user, index;

	sc = (struct sigcontext_struct *) (&sig + 1);
	is_user = set_user_thread(NULL, 0, 0);
	if(is_user) fill_in_regs(process_state(NULL, NULL, NULL), sc);
	change_sig(SIGUSR1, 1);
	lock_trap();
	index = segfault_index++;
	if(segfault_index == 1024) segfault_index = 0;
	unlock_trap();
	nsegfaults++;
	segfault_record[index].address = SC_FAULT_ADDR(sc);
	segfault_record[index].pid = getpid();
	segfault_record[index].is_write = SC_FAULT_WRITE(sc);
	new_ip = segv(SC_FAULT_ADDR(sc), sc->eip, SC_FAULT_WRITE(sc), is_user);
	if(new_ip != 0)	sc->eip = new_ip;
	if(is_user) interrupt_end();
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
