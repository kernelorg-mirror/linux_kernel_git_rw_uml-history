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
#include <asm/ptrace.h>
#include <asm/sigcontext.h>
#include "user_util.h"
#include "kern_util.h"
#include "user.h"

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

static void fill_in_sigcontext(struct sigcontext *sc, unsigned long *regs,
			       unsigned long cr2, int err)
{
  sc->ebx = regs[EBX];
  sc->ecx = regs[ECX];
  sc->edx = regs[EDX];
  sc->esi = regs[ESI];
  sc->edi = regs[EDI];
  sc->ebp = regs[EBP];
  sc->eax = regs[EAX];
  sc->ds = regs[DS];
  sc->es = regs[ES];
  sc->fs = regs[FS];
  sc->gs = regs[GS];
  sc->eip = regs[EIP];
  sc->cs = regs[CS];
  sc->eflags = regs[EFL];
  sc->esp_at_signal = regs[UESP];
  sc->ss = regs[SS];
  sc->err = err;
  sc->cr2 = cr2;
}

void fill_in_regs(unsigned long *regs, void *sc_ptr)
{
  struct sigcontext *sc;

  sc = sc_ptr;
  regs[EBX] = sc->ebx;
  regs[ECX] = sc->ecx;
  regs[EDX] = sc->edx;
  regs[ESI] = sc->esi;
  regs[EDI] = sc->edi;
  regs[EBP] = sc->ebp;
  regs[EAX] = sc->eax;
  regs[DS] = sc->ds;
  regs[ES] = sc->es;
  regs[FS] = sc->fs;
  regs[GS] = sc->gs;
  regs[EIP] = sc->eip;
  regs[CS] = sc->cs;
  regs[EFL] = sc->eflags;
  regs[UESP] = sc->esp_at_signal;
  regs[SS] = sc->ss;
}

void signal_handler(void *task, unsigned long h, int sig)
{
  void (*handler)(int, struct sigcontext);
  struct sigcontext sc;
  unsigned long *regs, cr2;
  int err;

  regs = process_state(task, &cr2, &err);
  fill_in_sigcontext(&sc, regs, cr2, err);
  handler = (void (*)(int, struct sigcontext)) h;
  set_user_thread(task, 1, 0);
  (*handler)(sig, sc);
  set_user_thread(task, 0, 0);
}

void set_sigstack(void *sig_stack, int sig, void (*handler)(int), 
		  int nodefer, ...)
{
  struct sigaction action;
  stack_t stack;
  va_list ap;
  int mask;

  va_start(ap, nodefer);
  action.sa_handler = handler;
  sigemptyset(&action.sa_mask);
  while((mask = va_arg(ap, int)) != -1){
    sigaddset(&action.sa_mask, mask);
  }
  if(nodefer) action.sa_flags = SA_NODEFER;
  else action.sa_flags = 0;
  action.sa_restorer = NULL;
  if(sig_stack != NULL){
    stack.ss_sp = (__ptr_t) sig_stack;
    stack.ss_flags = 0;
    stack.ss_size = 2 * page_size() - sizeof(void *);
    if(sigaltstack(&stack, NULL) != 0)
      panic("sigaltstack failed");
    action.sa_flags |= SA_ONSTACK;
  }    
  if(sigaction(sig, &action, NULL) < 0)
    panic("sigaction failed");
}

void fork_handler(int sig)
{  
  finish_fork();
  syscall_handler(0);
}

static void io_handler(int sig)
{
  printf("thread got SIGIO\n");
  stop();
}

int trampoline(void *sig_stack)
{
  set_sigstack(sig_stack, SIGSEGV, segv_handler, 0, SIGVTALRM, SIGUSR1, -1);
  set_sigstack(sig_stack, SIGUSR1, fork_handler, 1, SIGVTALRM, -1);
  set_sigstack(NULL, SIGUSR2, process_stack_handler, 1, -1);
  set_sigstack(sig_stack, SIGVTALRM, timer_handler, 0, SIGUSR1, -1);
  set_timers();
  if(ptrace(PTRACE_TRACEME, 0, 0, 0) < 0)
    panic("ptrace PTRACE_TRACEME failed");
  set_cmdline(current_cmd());
  
  kill(getpid(), SIGSTOP);
  return(0);
}

int start_fork_tramp(unsigned long *saved_regs, unsigned long sig_stack,
		     unsigned long temp_stack)
{
  unsigned long sp;
  int new_pid;

  /* The trampoline will run on the temporary stack */
  sp = stack_sp(temp_stack);

  /* Start the process and wait for it to stop itself */
  new_pid = clone(trampoline, (void *) sp, CLONE_FILES | SIGCHLD, 
		  (void *) sig_stack);
  wait_for_stop(new_pid, SIGSTOP, 0);

  /* Set the child return value to 0  */
  saved_regs[EAX] = 0;

  return(new_pid);
}

void trace_myself(void)
{
  if(ptrace(PTRACE_TRACEME, 0, 0, 0) < 0)
    panic("ptrace failed in trace_myself");
}

struct reg_fd reg_fd[32];
static int next_reg = 0;
static fd_set input_fds;
static int max_fd;
static int input_pipe[2];

void setup_input(void)
{
  FD_ZERO(&input_fds);
  if(pipe(input_pipe) < 0){
    perror("pipe");
    exit(1);
  }
  FD_SET(input_pipe[0], &input_fds);
  max_fd = input_pipe[0] + 1;
}

int input_loop(void)
{
  fd_set fds;
  struct input_info info;
  int i, j, n;

  signal(SIGIO, io_handler);
  while(1){
    fds = input_fds;
    n = select(max_fd + 1, &fds, NULL, NULL, NULL);
    if(FD_ISSET(input_pipe[0], &fds)){
      if((n = read(input_pipe[0], &info, sizeof(info))) != sizeof(info)){
	printf("read from input_pipe returned %d, errno = %d\n", n, errno);
      }
      else {
	switch(info.op){
	case INPUT_REBOOT:
	  return(1);
	case INPUT_HALT:
	  return(0);
	case INPUT_NEW_FD:
	  reg_fd[next_reg].fd = info.u.new_fd.fd;
	  reg_fd[next_reg++].proc = info.u.new_fd.proc;
	  FD_SET(info.u.new_fd.fd, &input_fds);
	  if(info.u.new_fd.fd >= max_fd) max_fd = info.u.new_fd.fd + 1;
	  break;
	case INPUT_FORGET_FD:
	  FD_CLR(info.u.fd, &input_fds);
	  break;
	case INPUT_CB:
	  (*info.u.cb.proc)((void *) info.u.cb.data);
	  break;
	case INPUT_ENABLE_FD:
	  FD_SET(info.u.fd, &input_fds);
	  break;
	default:
	  printf("Bogus input loop request : %d\n", info.op);
	  break;

	}
      }
    }
    for(i=0;i<max_fd;i++){
      if(FD_ISSET(i, &fds)){
	for(j=0;j<next_reg;j++){
	  if(reg_fd[j].fd == i){
	    FD_CLR(i, &input_fds);
	    input_notify(j);
	    break;
	  }
	}
      }
    }
  }
}

void input_op(int op)
{
  struct input_info info;
  int n;

  info.op = op;
  if((n = write(input_pipe[1], &info, sizeof(info))) != sizeof(info))
    printk("write to input_pipe returned %d, errno = %d\n", n, errno);
}

void input_new_fd(void (*proc)(int), int fd)
{
  struct input_info info;
  int n;

  info.op = INPUT_NEW_FD;
  info.u.new_fd.fd = fd;
  info.u.new_fd.proc = proc;
  if((n = write(input_pipe[1], &info, sizeof(info))) != sizeof(info))
    printk("write to input_pipe returned %d, errno = %d\n", n, errno);
}

void input_forget_fd(int fd)
{
  struct input_info info;
  int n;

  info.op = INPUT_FORGET_FD;
  info.u.fd = fd;
  if((n = write(input_pipe[1], &info, sizeof(info))) != sizeof(info))
    printk("write to input_pipe returned %d, errno = %d\n", n, errno);
}

void input_cb(void (*proc)(void *), void *arg, int arg_len)
{
  struct input_info info;
  int n;

  info.op = INPUT_CB;
  info.u.cb.proc = proc;
  if(arg_len > sizeof(info.u.cb.data)) panic("Too much data in input_cb");
  memcpy(info.u.cb.data, arg, arg_len);
  if((n = write(input_pipe[1], &info, sizeof(info))) != sizeof(info))
    printk("write to input_pipe returned %d, errno = %d\n", n, errno);
}

void enable_fd(int fd)
{
  struct input_info info;
  int n;

  info.op = INPUT_ENABLE_FD;
  info.u.fd = fd;
  if((n = write(input_pipe[1], &info, sizeof(info))) != sizeof(info))
    printf("write to input_pipe returned %d, errno = %d\n", n, errno);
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

void start_syscall(void *task, int pid)
{
  unsigned long *syscall_regs;

  if(ptrace(PTRACE_CONT, pid, 0, SIGUSR1) < 0)
    panic("Couldn't continue forked process");
  wait_for_stop(pid, SIGSTOP, 0);
  syscall_regs = syscall_state(task, NULL, NULL);
  if(ptrace(PTRACE_GETREGS, pid, 0, syscall_regs) < 0)
    panic("Couldn't get syscall state");
  save_syscall_stack(task, syscall_regs[UESP]);
}

void continue_fork(void *task, int pid, unsigned long *regs)
{
  start_syscall(task, pid);
  if(ptrace(PTRACE_SETREGS, pid, 0, regs) < 0)
    panic("Couldn't restore registers");
}

void setup_altstack(unsigned long stack, int stack_size)
{
  unsigned long sp, *regs;
  int pid;

  sp = stack + stack_size - sizeof(void *);
  pid = clone(alt_stack_handler, (void *) sp, 
	      CLONE_VM | CLONE_FILES | SIGCHLD, NULL);
  wait_for_stop(pid, SIGSTOP, 0);
  regs = altstack_state(NULL, NULL, NULL);
  if(ptrace(PTRACE_GETREGS, pid, 0, regs) < 0)
    panic("Couldn't get altstack state");
  save_altstack(NULL, regs[UESP]);
  kill(pid, SIGKILL);
  if(waitpid(pid, NULL, WNOHANG) < 0) 
    printk("setup_altstack : waitpid failed, errno = %d\n", errno);
}

void change_sig(int signal, int on)
{
  sigset_t sigset;

  sigemptyset(&sigset);
  sigaddset(&sigset, signal);
  sigprocmask(on ? SIG_UNBLOCK : SIG_BLOCK, &sigset, NULL);
}
