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

void signal_deliverer(int sig)
{
  void *task;
  unsigned long args[5], regs[17];
  long result;
  int syscall;

#ifdef __SMP__
  task = cpu_tasks[pid_to_processor_id(getpid())].task;
#else
  task = get_current_task();
#endif
  syscall = redoing_syscall(task, args, &result);
  memcpy(regs, process_state(task), sizeof(regs));
  deliver_signals(task);
  if(syscall != -1){
    /*    printf("Redoing syscall\n"); */
    store_syscall(task, syscall, args[0], args[1], args[2], args[3], args[4]);
    set_syscall_result(task, result, 1);
    memcpy(process_state(task), regs, sizeof(regs));
    kill(getpid(), SIGSTOP);
  }
  else set_user_thread(task, 1);
}

void syscall_handler(int unused)
{
  unsigned long args[5], result;
  void (*old_handler)(int);
  int index, syscall, again;

  if(current_pid(NULL) == 1){
    set_sigstack(current_sigstack(NULL), SIGSEGV, user_segv_handler, 0, 
		 SIGVTALRM);
  }
  set_signal_handler(SIGSEGV, user_segv_handler);
  kill(getpid(), SIGSTOP);
  old_handler = set_signal_handler(SIGSEGV, kern_segv_handler);
  lock_syscall();
  if(syscall_index == 1024) syscall_index = 0;
  index = syscall_index;
  syscall_index++;
  unlock_syscall();
  syscall = current_syscall(NULL, args);
  syscall_record[index].syscall = syscall;
  syscall_record[index].pid = current_pid(NULL);
  syscall_record[index].result = 0xdeadbeef;
  gettimeofday(&syscall_record[index].start, NULL);
  result = execute_syscall(syscall, args);
  again = 0;
  if((result == -ERESTARTNOHAND) || (result == -ERESTARTSYS) || 
     (result == -ERESTARTNOINTR))
    again = do_signal(NULL, &result, NULL);
  syscall_record[index].result = result;
  gettimeofday(&syscall_record[index].end, NULL);
  ret_from_sys_call(NULL);
  set_syscall_result(NULL, result, again);
  set_signal_handler(SIGSEGV, old_handler);
  kill(getpid(), SIGSTOP);
}

void finish_syscall(int pid, void *task, long result, int again)
{
  void *stack;
  unsigned long *regs;
  int tracing, sig, cont_type, n;

  tracing = 1;
  sig = 0;
  regs = process_state(task);
  regs[EAX] = result;
  if(ptrace(PTRACE_SETREGS, pid, 0, regs) < 0)
    panic("Couldn't set system call return value");
  if(have_signals(task)){
    kill(pid, SIGUSR2);
    if(ptrace(PTRACE_CONT, pid, 0, 0) < 0)
      panic("Couldn't continue proc into signal");
    wait_for_stop(pid, SIGUSR2);
    sig = SIGUSR2;
    tracing = 0;
  }
  else if(again){
    /*    PROC_UNTESTED(); */
    regs = syscall_state(task, &stack, &n);
    if(ptrace(PTRACE_SETREGS, pid, 0, regs) < 0)
      panic("Couldn't restart system call");
    memcpy((void *) regs[UESP], stack, n);
    tracing = 0;
  }
  set_tracing(task, tracing);
  if(tracing == 1) cont_type = PTRACE_SYSCALL;
  else cont_type = PTRACE_CONT;
  if(ptrace(cont_type, pid, 0, sig) != 0)
    panic("Couldn't continue after system call");
}

void do_syscall(void *task, int pid)
{
  void *stack;
  unsigned long *regs;
  int syscall, n;

  regs = process_state(task);
  if(ptrace(PTRACE_GETREGS, pid, 0, regs) < 0)
    panic("Couldn't read registers");

  syscall = regs[ORIG_EAX];
  if(syscall < 1){
    panic("syscall == %d, errno = %d\n", syscall, errno);
  }
  else if(syscall == __NR_sigreturn){
    if(ptrace(PTRACE_SYSCALL, pid, 0, 0) < 0)
      panic("do_syscall : Couldn't continue past sigreturn call");
    wait_for_stop(pid, SIGTRAP);
    if(ptrace(PTRACE_SYSCALL, pid, 0, 0) < 0)
      panic("do_syscall : Couldn't continue past sigreturn return");
    return;
  }
  store_syscall(task, syscall, regs[EBX], regs[ECX], regs[EDX], regs[ESI],
		regs[EDI]);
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

  set_tracing(task, 0);
  regs = syscall_state(task, &stack, &n);
  if(ptrace(PTRACE_SETREGS, pid, 0, regs) < 0)
    panic("Couldn't set system call state");
  memcpy((void *) regs[UESP], stack, n);
  if(ptrace(PTRACE_CONT, pid, 0, 0) < 0) panic("Couldn't start system call");
}
