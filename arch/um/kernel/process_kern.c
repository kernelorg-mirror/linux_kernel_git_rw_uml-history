#include "linux/sched.h"
#include "linux/interrupt.h"
#include "linux/mm.h"
#include "linux/malloc.h"
#include "linux/utsname.h"
#include "linux/fs.h"
#include "linux/utime.h"
#include "linux/smp_lock.h"
#include "asm/unistd.h"
#include "asm/mman.h"
#include "asm/segment.h"
#include "asm/stat.h"
#include "asm/pgtable.h"
#include "asm/pgalloc.h"
#include "user_util.h"
#include "kern_util.h"
#include "kern.h"

struct task_struct *get_task(int pid, int require)
{
  struct task_struct *task;

  for_each_task(task){
    if(task->pid == pid) return(task);
  }
  if(require) panic("get_task couldn't find a task\n");
  return(NULL);
}

int external_pid(struct task_struct *task)
{
  if(task == NULL) task = current;
  return(task->thread.extern_pid);
}

int current_external_pid(void)
{
  return(external_pid(NULL));
}

unsigned long alloc_new_stack(void)
{
  unsigned long page;

  if((page = __get_free_page(GFP_KERNEL)) == 0)
    panic("Couldn't allocate new stack");
  stack_protections(page, PAGE_SIZE);
  return(page);
}

void free_stack(unsigned long stack)
{
  free_page(stack);
}

void set_extern_pid(int task_pid, int pid)
{
  struct task_struct *task;

  if(task_pid == 0) task = &init_task;
  else task = get_task(task_pid, task_pid);
  task->thread.extern_pid = pid;
}

int setting_mode = 0;

int set_user_thread(int on)
{
  int ret, sigs;

  if(on == current->thread.tracing) return(on);
  sigs = set_signals(1);
  if(setting_mode){
    *((int *) 0) = 0;
  }
  setting_mode = 1;
  ret = current->thread.tracing;
  current->thread.want_tracing = on;
  if(on) trap_pid(getpid());
  else getpid();
  setting_mode = 0;
  set_signals(sigs);
  return(ret);
}

void set_tracing(int tracing)
{
  current->thread.tracing = tracing;
  current->thread.want_tracing = tracing;
}

int is_tracing(void)
{
  return(current->thread.tracing);
}

int get_want_tracing(void)
{
  return(current->thread.want_tracing);
}

static int new_thread_proc(void *unused)
{
  int (*fn)(void *), pid;
  void *arg;

  trace_myself();
  set_signal_handler(SIGSEGV, kern_segv_handler);
  pid = getpid();
  fn = current->thread.request.u.thread.proc;
  arg = current->thread.request.u.thread.arg;
  stop_pid(pid);
  set_cmdline("(kernel thread)");
  return((*fn)(arg));
}

static int start_kernel_thread(unsigned long flags)
{
  pid_t extern_pid, pid;
  unsigned long stack, sp;
  int clone_flags;

  stack = alloc_new_stack();
  sp = stack + PAGE_SIZE - sizeof(void *);
  clone_flags = flags | CLONE_FILES | SIGCHLD;
  extern_pid = clone_and_wait(new_thread_proc, (void *) sp, clone_flags);
  pid = do_fork(CLONE_VM | flags, 0, NULL);
  if(pid < 0) panic("do_fork failed in kernel_thread");
  set_extern_pid(pid, extern_pid);
  current->thread.request.u.thread.new_pid = pid;
  return((int) pid);
}

int kernel_thread(int (*fn)(void *), void * arg, unsigned long flags)
{
  current->thread.request.op = OP_THREAD;
  current->thread.request.u.thread.proc = fn;
  current->thread.request.u.thread.arg = arg;
  current->thread.request.u.thread.flags = flags;
  usr1_pid(getpid());
  return(current->thread.request.u.thread.new_pid);
}

void switch_mm(struct mm_struct *prev, struct mm_struct *next, 
	       struct task_struct *tsk, unsigned cpu)
{
	if (prev != next) 
		clear_bit(cpu, &prev->cpu_vm_mask);
	set_bit(cpu, &next->cpu_vm_mask);
}

static void _switch_to(struct task_struct *prev, struct task_struct *next)
{
  current_task->thread.request.op = OP_SWITCH;
  current_task->thread.request.u.switch_to = next;
  usr1_pid(getpid());
  flush_tlb_kernel_vm();
}

void switch_to(void *prev, void *next, void *last)
{
  _switch_to(prev, next);
}

void do_bh(void)
{
  if((bh_mask & bh_active) != 0) do_bottom_half();
}

void ret_from_sys_call(void)
{
  do_bh();
  if(current->need_resched != 0) schedule();
  if(current->sigpending != 0) do_signal(NULL, NULL);
}

void release_thread(struct task_struct *task)
{
  pgd_t *pgd;
  pmd_t *pmd;
  int i;

  free_stack(task->thread.signal_stack);
  pgd = (pgd_t *) task->thread.real_mm->pgd;
  for(i=0;i<USER_PGD_PTRS;i++){
    pmd = pmd_offset(&pgd[i], 0);
    if(pmd_present(*pmd)) free_page(pmd_page(*pmd));
  }
  free_page((unsigned long) task->thread.real_mm->pgd);
  kfree(task->thread.real_mm);
  kill_pid(task->thread.extern_pid);
}

int copy_thread(int nr, unsigned long clone_flags, unsigned long esp,
		 struct task_struct * p, struct pt_regs * regs)
{
  p->thread = (struct thread_struct) INIT_THREAD;
  p->thread.tracing = current->thread.forking;
  p->thread.real_mm = kmalloc(sizeof(*p->thread.real_mm), GFP_KERNEL);
  *p->thread.real_mm = ((struct mm_struct) EMPTY_MM);
  if(current->thread.forking){
    p->thread.signal_stack = alloc_new_stack();
    p->thread.tracing = 1;
    p->thread.want_tracing = 1;
    current->thread.request.op = OP_FORK;
    current->thread.request.u.fork.sigstack = p->thread.signal_stack;
    current->thread.request.u.fork.tramp_stack = alloc_new_stack();
    usr1_pid(getpid());
    free_stack(current->thread.request.u.fork.tramp_stack);
    p->thread.extern_pid = current->thread.request.u.fork.pid;
  }
  current->need_resched = 1;
  return(0);
}

void add_input_request(int op, int fd, void (*proc)(int))
{
  if((current_task->thread.request.op == OP_INPUT) && 
     (current_task->thread.request.u.input_request.op != INPUT_NONE))
    panic("Unfinished input request");
  current_task->thread.request.op = OP_INPUT;
  current_task->thread.request.u.input_request.op = op;
  current_task->thread.request.u.input_request.fd = fd;
  current_task->thread.request.u.input_request.proc = proc;
  usr1_pid(getpid());
}

int do_proc_op(int pid)
{
  int op, new_pid;

  op = current->thread.request.op;
  switch(op){
  case OP_NONE:
    break;
  case OP_EXEC:
    kern_finish_exec(current->thread.request.u.exec.ip,
		     current->thread.request.u.exec.sp, pid);
    break;
  case OP_SWITCH:
    current_task = current_task->thread.request.u.switch_to;
    break;
  case OP_THREAD:
    start_kernel_thread(current->thread.request.u.thread.flags);
    break;
  case OP_INPUT:
    current->thread.request.u.input_request.pid = getpid();
    usr1_and_wait(get_main_pid());
    break;
  case OP_FORK:
    new_pid = start_fork_tramp(current->thread.request.u.fork.regs,
			       current->thread.request.u.fork.sigstack,
			       current->thread.request.u.fork.tramp_stack);
    current->thread.request.u.fork.pid = new_pid;
    break;
  default:
    panic("Bad op in do_proc_op");
    break;
  }
  current->thread.request.op = OP_NONE;
  return(op);
}

unsigned long stack_sp(unsigned long page)
{
  return(page + PAGE_SIZE - sizeof(void *));
}

int current_pid(void)
{
  if(current != NULL) return(current->pid);
  else return(-1);
}

int cpu_idle(void)
{
  while(1){
	/* endless idle loop with no priority at all */
	current->priority = 0;
	current->counter = -100;

		/*
		 * although we are an idle CPU, we do not want to
		 * get into the scheduler unnecessarily.
		 */
	if (current->need_resched) {
	        schedule();
		check_pgt_cache();
	}
  }
  return(0);
}

unsigned long *fork_regs(void)
{
  return(current->thread.request.u.fork.regs);
}

int page_size(void)
{
  return(PAGE_SIZE);
}

int get_input_request(int *fd_out, void (**proc_out)(int), int *pid_out)
{
  int op;

  op = current_task->thread.request.u.input_request.op;
  *pid_out = -1;
  if(op == INPUT_NEW_FD){
    *fd_out = current_task->thread.request.u.input_request.fd;
    *proc_out = current_task->thread.request.u.input_request.proc;
    *pid_out = current_task->thread.request.u.input_request.pid;
  } current_task->thread.request.op = OP_NONE;
  current_task->thread.request.u.input_request.op = INPUT_NONE;
  return(op);
}

char *current_comm(void)
{
  return(current->comm);
}

unsigned long current_sigstack(void)
{
  return(current->thread.signal_stack);
}

unsigned long forced_fault(void)
{
  unsigned long ret;

  ret = current->thread.forced_fault;
  current->thread.forced_fault = 0;
  return(ret);
}

void set_forced_fault(unsigned long addr)
{
  current->thread.forced_fault = addr;
}

char *current_cmd(void)
{
  pgd_t *pgd;
  pmd_t *pmd;
  pte_t *pte;
  unsigned long arg;
  
  pgd = pgd_offset(current->mm, current->mm->arg_start);
  pmd = pmd_offset(pgd, current->mm->arg_start);
  if(!pmd_present(*pmd)) return("(unknown)");
  pte = pte_offset(pmd, current->mm->arg_start);
  if(!pte_present(*pte)) return("(unknown)");
  arg = (pte_val(*pte) & PAGE_MASK) + (current->mm->arg_start & ~PAGE_MASK);
  return((char *) arg);
}

void force_sigbus(void)
{
  printk("Killing pid %d because of a lack of memory\n", current->pid);
  lock_kernel();
  sigaddset(&current->signal, SIGBUS);
  recalc_sigpending(current);
  current->flags |= PF_SIGNALED;
  do_exit(SIGBUS | 0x80);
}
