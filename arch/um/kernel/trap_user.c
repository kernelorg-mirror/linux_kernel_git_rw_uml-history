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

static void signal_segv(int sig)
{
  printk("Seg fault in signals\n");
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
extern int syscall_1615;

int signals(void *arg)
{
  struct init_thread *init_info;
  int status, pid, sig, cont_type, tracing, want_tracing, op, init_pid;
  int last_index, execing_pid;

  signal(SIGSEGV, signal_segv);
  signal(SIGUSR1, signal_usr1);
  register_pid(getpid(), 0);
  printk("signal thread pid = %d\n", getpid());
  execing_pid = 0;
  init_info = arg;
  init_pid = clone(signal_tramp, init_info->sp, CLONE_FILES | SIGCHLD, 
		   init_info->proc);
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
	printk("Last execing pid was %d\n", execing_pid);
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
      signal_record[signal_index].addr = 0;
      signal_record[signal_index++].signal = sig;
      tracing = is_tracing();
      want_tracing = get_want_tracing();
      switch(sig){
      case SIGUSR1:
	sig = 0;
	if((op = do_proc_op(pid)) != OP_NONE){
	  if(op == OP_EXEC){
	    execing_pid = pid;
	    continue;
	  }
	  else if(op == OP_SWITCH){
	    kill(current_external_pid(), SIGCONT);
	    continue;
	  }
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
	PROC_UNTESTED();
	break;
      case SIGTRAP:
	sig = 0;
	if((tracing == want_tracing) && (tracing != 0)){
	  do_syscall(pid);
	  continue;
	}
	break;
      case SIGUSR2:
	if(is_tracing()) panic("tracing in a system call");
	break;
      case SIGVTALRM:
	/* XXX this causes interrupts to be lost */
	if(sigs_blocked()){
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
      tracing = want_tracing;
      set_tracing(want_tracing);
      if(tracing != 0) cont_type = PTRACE_SYSCALL;
      else cont_type = PTRACE_CONT;
      if(ptrace(cont_type, pid, 0, sig) != 0){
	PROC_UNTESTED();
	printk("ptrace failed\n");
      }
    }
  }
  return(0);
}

int nsegfaults = 0;

static void segv_handler(struct sigcontext_struct *sc)
{
  nsegfaults++;
  segfault_record[segfault_index].address = sc->cr2;
  segfault_record[segfault_index].pid = getpid();
  segfault_record[segfault_index++].is_write = sc->err & 2;
  if(segfault_index == 1024) segfault_index = 0;
  segv(sc->cr2, sc->err & 2);
}

void kern_segv_handler(int sig)
{
  struct sigcontext_struct *sc;

  sc = (struct sigcontext_struct *) (&sig + 1);
  segv_handler(sc);
}

void user_segv_handler(int sig)
{
  struct sigcontext_struct *sc;
  unsigned long addr;
  int is_user;

  sc = (struct sigcontext_struct *) (&sig + 1);
  if((addr = forced_fault()) != 0){
    sc->cr2 = addr;
    sc->err = 2;
    segv_handler(sc);
    kill(getpid(), SIGSTOP);
  }
  else {
    block_signals();
    is_user = set_user_thread(0);
    segv_handler(sc);
    set_user_thread(is_user);
    unblock_signals();
  }
}
