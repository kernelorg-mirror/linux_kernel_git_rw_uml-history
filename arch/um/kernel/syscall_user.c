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

struct {
  int syscall;
  int pid;
  int result;
  struct timeval start;
  struct timeval end;
} syscall_record[1024];

int syscall_index = 0;

static void really_do_syscall(int sig)
{
  unsigned long args[5];
  int syscall, result;

  syscall = current_syscall(args);
  result = execute_syscall(syscall, args);
  set_syscall_result(result, 0);
}

static void really_do_vfork(int sig)
{
  void (*old_handler)(int);
  unsigned long args[5];
  int index, result, syscall;

  set_user_thread(0);
  syscall = current_syscall(args);
  old_handler = set_signal_handler(SIGSEGV, kern_segv_handler);
  if(syscall_index == 1024) syscall_index = 0;
  index = syscall_index;
  syscall_index++;
  syscall_record[index].syscall = syscall;
  syscall_record[index].pid = current_pid();
  syscall_record[index].result = 0xdeadbeef;
  gettimeofday(&syscall_record[index].start, NULL);
  result = execute_syscall(syscall, args);
  set_sigstack((void *) current_sigstack(), SIGUSR2, syscall_handler, 0, 1, 
	       -1);
  syscall_record[index].result = result;
  gettimeofday(&syscall_record[index].end, NULL);
  set_syscall_result(result, 1);
  set_signal_handler(SIGSEGV, old_handler);
  set_user_thread(1);  
}

void syscall_handler(int sig)
{
  struct sigaction action;
  void (*old_handler)(int);
  unsigned long args[5];
  int index, again, result, syscall, signalled;

  set_user_thread(0);
  syscall = current_syscall(args);
  if(syscall == __NR_vfork){
    set_sigstack((void *) current_sigstack(), SIGUSR2, really_do_vfork, 1, 1,
		 -1);
    set_user_thread(1);
    return;
  }
  old_handler = set_signal_handler(SIGSEGV, kern_segv_handler);
  if(syscall_index == 1024) syscall_index = 0;
  index = syscall_index;
  syscall_index++;
  syscall_record[index].syscall = syscall;
  syscall_record[index].pid = current_pid();
  syscall_record[index].result = 0xdeadbeef;
  gettimeofday(&syscall_record[index].start, NULL);
  sigaction(SIGUSR2, NULL, &action);
  set_sigstack((void *) current_sigstack(), SIGUSR2, really_do_syscall, 1, 1,
	       -1);
  do {
    again = 0;
    store_syscall(syscall, args[0], args[1], args[2], args[3], args[4]);
    kill(getpid(), SIGUSR2);
    if(syscall == __NR_rt_sigsuspend){
      do {
	signalled = 0;
	store_syscall(__NR_pause, 0, 0, 0, 0, 0);
	kill(getpid(), SIGUSR2);
	sigaction(SIGUSR2, &action, NULL);  
	do_signal(&result, &signalled);
	set_sigstack((void *) current_sigstack(), SIGUSR2, 
		     really_do_syscall, 1, 1, -1);
      } while(signalled == 0);
      result = -EINTR;
    }
    else {
      result = temp_syscall_result();
      if((result == -ERESTARTNOHAND) || (result == -ERESTARTSYS) || 
	 (result == -ERESTARTNOINTR)){
	sigaction(SIGUSR2, &action, NULL);  
	again = do_signal(&result, NULL);
	set_sigstack((void *) current_sigstack(), SIGUSR2, 
		     really_do_syscall, 1, 1, -1);
      }
    }
  } while(again);
  sigaction(SIGUSR2, &action, NULL);  
  ret_from_sys_call();
  syscall_record[index].result = result;
  gettimeofday(&syscall_record[index].end, NULL);
  set_syscall_result(result, 1);
  set_signal_handler(SIGSEGV, old_handler);
  set_user_thread(1);
}

#define SIGFRAME_SLOP 512

void do_syscall(int pid)
{
  unsigned long args[5], sp;
  int syscall, result;

  syscall = ptrace(PTRACE_PEEKUSER, pid, ORIG_EAX * 4, NULL);
  if(syscall == -1){
    printk("ptrace PTRACE_PEEKUSER failed, errno = %d\n", errno);
    PROC_UNTESTED();
  }
  if(syscall == __NR_sigreturn){
    if(ptrace(PTRACE_SYSCALL, pid, 0, 0) < 0)
      panic("do_syscall : Couldn't continue past sigreturn call");
    wait_for_stop(pid, SIGTRAP);
    if(have_syscall_result(&result)){
      if(ptrace(PTRACE_POKEUSER, pid, EAX * 4, result) < 0)
	panic("do_syscall_result : Couldn't assign syscall result");
    }
    if(ptrace(PTRACE_SYSCALL, pid, 0, 0) < 0)
      panic("do_syscall : Couldn't continue past sigreturn return");
    return;
  }
  args[0] = ptrace(PTRACE_PEEKUSER, pid, EBX * 4, NULL);
  args[1] = ptrace(PTRACE_PEEKUSER, pid, ECX * 4, NULL);
  args[2] = ptrace(PTRACE_PEEKUSER, pid, EDX * 4, NULL);
  args[3] = ptrace(PTRACE_PEEKUSER, pid, ESI * 4, NULL);
  args[4] = ptrace(PTRACE_PEEKUSER, pid, EDI * 4, NULL);
  store_syscall(syscall, args[0], args[1], args[2], args[3], args[4]);
  if((ptrace(PTRACE_POKEUSER, pid, ORIG_EAX * 4, __NR_getpid) < 0) ||
     (ptrace(PTRACE_SYSCALL, pid, 0, 0) < 0)){
    printk("Failed to change syscall number to __NR_getpid\n");
    printk("You probably didn't apply the ptrace patch to your hosting "
	   "kernel\n");
    panic("do_syscall : Couldn't force getpid");
  }
  wait_for_stop(pid, SIGTRAP);

  /* In case this is a fork or vfork, save the registers so they can be
   * restored after the trampoline has finished setting up 
   */
  if(ptrace(PTRACE_GETREGS, pid, 0, fork_regs()) < 0)
    panic("Couldn't read registers");

  sp = ptrace(PTRACE_PEEKUSER, pid, UESP * 4, 0);
  if((sp & ~PAGE_MASK) < SIGFRAME_SLOP){
    set_forced_fault(sp - SIGFRAME_SLOP);
    kill(pid, SIGSEGV);
    set_tracing(0);
    if(ptrace(PTRACE_CONT, pid, 0, 0) < 0)
      panic("Couldn't force seg fault");
    wait_for_stop(pid, SIGSEGV);
    if(ptrace(PTRACE_CONT, pid, 0, SIGSEGV) < 0)
      panic("Couldn't force process through seg fault");
    wait_for_stop(pid, SIGSTOP);
    set_tracing(1);
    if(ptrace(PTRACE_SYSCALL, pid, 0, 0) < 0)
      panic("Couldn't force process beyond seg fault");
    wait_for_stop(pid, SIGTRAP);
  }

  if((syscall == __NR_fork) || (syscall == __NR_vfork)){
    if(syscall == __NR_vfork){

      /* The deal here is that vfork can't put a frame on the process stack.
	 If there is one, it will get trashed by the child on the way out, and
	 the parent, who is sharing that stack, will find that it has nothing
	 to return to.  This syscall mechanism by default puts a signal frame
	 on the process stack in case there are signals that need to be 
	 delivered.  For vfork, this can't be allowed to happen, so the code 
	 below invokes syscall_handler on the process stack, which just resets 
	 the handler to really_do_vfork and returns in this case.  Then it 
	 sends another SIGUSR2 to invoke really_do_vfork on the signal stack 
	 and walks through that until it gets into the vfork.  At that point, 
	 everything is cool and will work without special treatment. */

      /* Send the first signal */
      kill(pid, SIGUSR2);
      if(ptrace(PTRACE_CONT, pid, 0, 0) < 0)
	panic("Couldn't continue proc into signal");
      wait_for_stop(pid, SIGUSR2);
      if(ptrace(PTRACE_SYSCALL, pid, 0, SIGUSR2) < 0)
	panic("Couldn't continue proc past first signal");
      /* In syscall_handler */
      wait_for_stop(pid, SIGTRAP);
      /* Tracing-off request */
      set_tracing(0);
      /* Reset handler and turn tracing back on */
      if(ptrace(PTRACE_CONT, pid, 0, 0) < 0)
	panic("Couldn't continue proc into syscall_handler");
      wait_for_stop(pid, SIGTRAP);
      /* Tracing back on */
      set_tracing(1);
      /* Coming out of signal handler */
      if(ptrace(PTRACE_SYSCALL, pid, 0, 0) < 0)
	panic("Couldn't continue proc out of syscall_handler");
      wait_for_stop(pid, SIGTRAP);
      syscall = ptrace(PTRACE_PEEKUSER, pid, ORIG_EAX * 4, NULL);
      if(syscall != __NR_sigreturn)
	panic("Expected __NR_sigreturn, got %d", syscall);
      /* Send second signal */
      kill(pid, SIGUSR2);
      if(ptrace(PTRACE_CONT, pid, 0, 0) < 0)
	panic("Couldn't continue proc into signal");
      wait_for_stop(pid, SIGUSR2);
      if(ptrace(PTRACE_SYSCALL, pid, 0, SIGUSR2) < 0)
	panic("Couldn't continue proc into really_do_vfork");
      /* In really_do_vfork */
      wait_for_stop(pid, SIGTRAP);
      /* Tracing off */
      set_tracing(0);
      /* Execute vfork, which goes to sleep */
      if(ptrace(PTRACE_CONT, pid, 0, 0) < 0)
	panic("Couldn't continue proc into vfork");
      return;
    }
  }

  kill(pid, SIGUSR2);
  if(ptrace(PTRACE_CONT, pid, 0, 0) < 0)
    panic("Couldn't continue proc into signal");
  wait_for_stop(pid, SIGUSR2);
  if(ptrace(PTRACE_SYSCALL, pid, 0, SIGUSR2) < 0)
    panic("Couldn't continue proc past first signal");
}
