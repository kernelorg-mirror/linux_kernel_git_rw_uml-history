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

static void really_do_vfork(int sig)
{
  void (*old_handler)(int);
  unsigned long args[5];
  int index, result, syscall;

  set_user_thread(NULL, 0);
  syscall = current_syscall(NULL, args);
  old_handler = set_signal_handler(SIGSEGV, kern_segv_handler);
  lock_syscall();
  if(syscall_index == 1024) syscall_index = 0;
  index = syscall_index;
  syscall_index++;
  unlock_syscall();
  syscall_record[index].syscall = syscall;
  syscall_record[index].pid = current_pid(NULL);
  syscall_record[index].result = 0xdeadbeef;
  gettimeofday(&syscall_record[index].start, NULL);
  result = execute_syscall(syscall, args);
  set_sigstack(current_sigstack(NULL), SIGUSR2, syscall_handler, 0, 1, -1);
  syscall_record[index].result = result;
  gettimeofday(&syscall_record[index].end, NULL);
  set_syscall_result(NULL, result, 0, 1);
  set_signal_handler(SIGSEGV, old_handler);
  set_user_thread(NULL, 1);
}

static void really_do_syscall(int sig)
{
  unsigned long args[5];
  int syscall, result, again;

  syscall = current_syscall(NULL, args);
  result = execute_syscall(syscall, args);
  again = 0;
  if((result == -ERESTARTNOHAND) || (result == -ERESTARTSYS) || 
     (result == -ERESTARTNOINTR))
    again = do_signal(NULL, &result, NULL);
  ret_from_sys_call(NULL);
  set_syscall_result(NULL, result, again, 0);
}

void syscall_handler(int sig)
{
  struct sigaction action;
  void (*old_handler)(int), *task;
  unsigned long args[5];
  int index, result, syscall, again;

#ifdef __SMP__
  task = cpu_tasks[pid_to_processor_id(getpid())].task;
#else
  task = get_current_task();
#endif
  syscall = current_syscall(task, args);
  if(syscall == __NR_vfork){
    set_sigstack(current_sigstack(task), SIGUSR2, really_do_vfork, 1, 1, -1);
    set_user_thread(task, 1);
    return;
  }
  old_handler = set_signal_handler(SIGSEGV, kern_segv_handler);
  lock_syscall();
  if(syscall_index == 1024) syscall_index = 0;
  index = syscall_index;
  syscall_index++;
  unlock_syscall();
  syscall_record[index].syscall = syscall;
  syscall_record[index].pid = current_pid(task);
  syscall_record[index].result = 0xdeadbeef;
  gettimeofday(&syscall_record[index].start, NULL);
  sigaction(SIGUSR2, NULL, &action);
  do {
    again = 0;
    store_syscall(task, syscall, args[0], args[1], args[2], args[3], args[4]);
    set_sigstack(current_sigstack(task), SIGUSR2, really_do_syscall, 1, 1, -1);
    kill(getpid(), SIGUSR2);
    result = temp_syscall_result(task, &again);
    sigaction(SIGUSR2, &action, NULL);
    deliver_signals(task);
  } while(again);
  syscall_record[index].result = result;
  gettimeofday(&syscall_record[index].end, NULL);
  set_syscall_result(task, result, 0, 1);
  set_signal_handler(SIGSEGV, old_handler);
  set_user_thread(task, 1);
}

#define SIGFRAME_SLOP 512

extern int doing_syscall(void *task, unsigned long ip);

int last_syscall_res = -1;

void do_syscall(void *task, int pid)
{
  unsigned long args[5], sp;
  int syscall, result;

  if(!doing_syscall(task, ptrace(PTRACE_PEEKUSER, pid, EIP * 4, NULL))){
    ptrace(PTRACE_SYSCALL, pid, 0, 0);
    return;
  }
  syscall = ptrace(PTRACE_PEEKUSER, pid, ORIG_EAX * 4, NULL);
  if(syscall == 0){
    panic("ptrace PTRACE_PEEKUSER returned 0, errno = %d\n", errno);
  }
  else if(syscall == -1){
    panic("ptrace PTRACE_PEEKUSER failed, errno = %d\n", errno);
  }
  if(syscall == __NR_sigreturn){
    if(ptrace(PTRACE_SYSCALL, pid, 0, 0) < 0)
      panic("do_syscall : Couldn't continue past sigreturn call");
    wait_for_stop(pid, SIGTRAP);
    if(have_syscall_result(task, &result)){
      if(ptrace(PTRACE_POKEUSER, pid, EAX * 4, result) < 0)
	panic("do_syscall_result : Couldn't assign syscall result");
      last_syscall_res = result;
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
  store_syscall(task, syscall, args[0], args[1], args[2], args[3], args[4]);
  if((ptrace(PTRACE_POKEUSER, pid, ORIG_EAX * 4, __NR_getpid) < 0) ||
     (ptrace(PTRACE_SYSCALL, pid, 0, 0) < 0)){
    printk("Failed to change syscall number to __NR_getpid\n");
    if(errno == EIO){
      printk("You probably didn't apply the ptrace patch to your hosting "
	     "kernel\n");
    }
    else printk("errno = %d\n", errno);
    panic("do_syscall : Couldn't force getpid");
  }
  wait_for_stop(pid, SIGTRAP);

  /* In case this is a fork or vfork, save the registers so they can be
   * restored after the trampoline has finished setting up 
   */
  if(ptrace(PTRACE_GETREGS, pid, 0, fork_regs(task)) < 0)
    panic("Couldn't read registers");

  sp = ptrace(PTRACE_PEEKUSER, pid, UESP * 4, 0);
  if((sp & ~PAGE_MASK) < SIGFRAME_SLOP){
    set_forced_fault(task, sp - SIGFRAME_SLOP);
    kill(pid, SIGSEGV);
    set_tracing(task, 0);
    if(ptrace(PTRACE_CONT, pid, 0, 0) < 0)
      panic("Couldn't force seg fault");
    wait_for_stop(pid, SIGSEGV);
    if(ptrace(PTRACE_CONT, pid, 0, SIGSEGV) < 0)
      panic("Couldn't force process through seg fault");
    wait_for_stop(pid, SIGSTOP);
    set_tracing(task, 1);
    if(ptrace(PTRACE_SYSCALL, pid, 0, 0) < 0)
      panic("Couldn't force process beyond seg fault");
    wait_for_stop(pid, SIGTRAP);
  }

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
    set_tracing(task, 0);
    /* Reset handler and turn tracing back on */
    if(ptrace(PTRACE_CONT, pid, 0, 0) < 0)
      panic("Couldn't continue proc into syscall_handler");
    wait_for_stop(pid, SIGTRAP);
    /* Tracing back on */
    set_tracing(task, 1);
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
    set_tracing(task, 0);
    /* Execute vfork, which goes to sleep */
    if(ptrace(PTRACE_CONT, pid, 0, 0) < 0)
      panic("Couldn't continue proc into vfork");
    return;
  }

  kill(pid, SIGUSR2);
  if(ptrace(PTRACE_CONT, pid, 0, 0) < 0)
    panic("Couldn't continue proc into signal");
  wait_for_stop(pid, SIGUSR2);
  set_tracing(task, 0);
  if(ptrace(PTRACE_CONT, pid, 0, SIGUSR2) < 0)
    panic("Couldn't continue proc past first signal");
}
