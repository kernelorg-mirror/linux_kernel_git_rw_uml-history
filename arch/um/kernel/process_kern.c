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
#include "asm/spinlock.h"
#include "user_util.h"
#include "kern_util.h"
#include "kern.h"

struct cpu_task cpu_tasks[NR_CPUS] = { [0 ... NR_CPUS - 1] = { -1, NULL } };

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

void free_stack(unsigned long stack)
{
  free_page(stack);
}

void set_extern_pid(int task_pid, int pid)
{
  struct task_struct *task;

  if(task_pid == 0) task = &init_task;
  else task = get_task(task_pid, 1);
  task->thread.extern_pid = pid;
}

int setting_mode = 0;

int set_user_thread(void *t, int on)
{
  struct task_struct *task;
  int ret, sigs;

  if(t == NULL) task = current;
  else task = t;
  if(on == task->thread.tracing) return(on);
  sigs = set_signals(task, 1);
  if(setting_mode){
    *((int *) 0) = 0;
  }
  setting_mode = 1;
  ret = task->thread.tracing;
  task->thread.want_tracing = on;
  if(on) trap_pid(getpid());
  else getpid();
  setting_mode = 0;
  set_signals(task, sigs);
  return(ret);
}

void set_tracing(void *task, int tracing)
{
  ((struct task_struct *) task)->thread.tracing = tracing;
  ((struct task_struct *) task)->thread.want_tracing = tracing;
}

int is_tracing(void *task)
{
  return(((struct task_struct *) task)->thread.tracing);
}

int get_want_tracing(void *task)
{
  return(((struct task_struct *) task)->thread.want_tracing);
}

static int new_thread_proc(void *t)
{
  struct task_struct *task;
  int (*fn)(void *), pid;
  void *arg;

  task = t;
  trace_myself();
  set_sigstack(t, SIGSEGV, kern_segv_handler, 1, 0, SIGVTALRM);
  pid = getpid();
  fn = task->thread.request.u.thread.proc;
  arg = task->thread.request.u.thread.arg;
  stop_pid(pid);
  set_cmdline("(kernel thread)");
  return((*fn)(arg));
}

unsigned long alloc_stack(void)
{
  unsigned long page;

  if((page = __get_free_page(GFP_KERNEL)) == 0)
    panic("Couldn't allocate new stack");
  stack_protections(page, PAGE_SIZE);
  return(page);
}

static int start_kernel_thread(struct task_struct *task, int (*fn)(void *),
			       void *arg, unsigned long flags)
{
  int extern_pid;
  unsigned long sp;
  int clone_flags;

  sp = ((unsigned long) task) + 2 * PAGE_SIZE - sizeof(void *);
  clone_flags = flags | CLONE_FILES | SIGCHLD;
  task->thread.request.u.thread.proc = fn;
  task->thread.request.u.thread.arg = arg;
  extern_pid = clone_and_wait(new_thread_proc, task, (void *) sp, clone_flags);
  return(extern_pid);
}

int kernel_thread(int (*fn)(void *), void * arg, unsigned long flags)
{
  struct task_struct *new_task;
  int pid;

  pid = do_fork(CLONE_VM | flags, 0, NULL);
  if(pid < 0) panic("do_fork failed in kernel_thread");
  new_task = get_task(pid, 1);
  current->thread.request.op = OP_THREAD;
  current->thread.request.u.thread.proc = fn;
  current->thread.request.u.thread.arg = arg;
  current->thread.request.u.thread.flags = flags;
  current->thread.request.u.thread.new_task = new_task;
  usr1_pid(getpid());
  new_task->thread.extern_pid = current->thread.request.u.thread.new_pid;
  return(pid);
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
  current->thread.request.op = OP_SWITCH;
  current->thread.request.u.switch_to = next;
  current->has_cpu = 0;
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

int ret_from_sys_call(void *t)
{
  struct task_struct *task;

  task = t;
  if(task == NULL) task = current;
  do_bh();
  if(task->sigpending != 0) do_signal(task, NULL, NULL);
  return(task->need_resched);
}

void release_thread(struct task_struct *task)
{
  pgd_t *pgd;
  pmd_t *pmd;
  int i;

  free_stack(task->thread.kernel_stack);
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
  p->thread.kernel_stack = (unsigned long) p;
  p->thread.tracing = current->thread.forking;
  p->thread.real_mm = kmalloc(sizeof(*p->thread.real_mm), GFP_KERNEL);
  *p->thread.real_mm = ((struct mm_struct) EMPTY_MM);
  if(current->thread.forking){
    p->thread.tracing = 1;
    p->thread.want_tracing = 1;
    current->thread.request.op = OP_FORK;
    current->thread.request.u.fork.sigstack = p->thread.kernel_stack;
    current->thread.request.u.fork.tramp_stack = alloc_stack();
    usr1_pid(getpid());
    free_stack(current->thread.request.u.fork.tramp_stack);
    p->thread.extern_pid = current->thread.request.u.fork.pid;
  }
  current->need_resched = 1;
  return(0);
}

void add_input_request(int op, int fd, void (*proc)(int))
{
  if((current->thread.request.op == OP_INPUT) && 
     (current->thread.request.u.input_request.op != INPUT_NONE))
    panic("Unfinished input request");
  current->thread.request.op = OP_INPUT;
  current->thread.request.u.input_request.op = op;
  current->thread.request.u.input_request.fd = fd;
  current->thread.request.u.input_request.proc = proc;
  usr1_pid(getpid());
}

DECLARE_MUTEX(input_sem);
void *input_task;

int do_proc_op(void *t, int proc_id)
{
  struct task_struct *task;
  int op, new_pid;

  task = t;
  op = task->thread.request.op;
  switch(op){
  case OP_NONE:
    break;
  case OP_EXEC:
    kern_finish_exec(task, task->thread.request.u.exec.ip,
		     task->thread.request.u.exec.sp, task->thread.extern_pid);
    break;
  case OP_SWITCH:
    task = task->thread.request.u.switch_to;
    cpu_tasks[proc_id].task = task;
    cpu_tasks[proc_id].pid = task->thread.extern_pid;
    cont_pid(task->thread.extern_pid);
    break;
  case OP_THREAD:
    new_pid = start_kernel_thread(task->thread.request.u.thread.new_task,
				  task->thread.request.u.thread.proc,
				  task->thread.request.u.thread.arg,
				  task->thread.request.u.thread.flags);
    task->thread.request.u.thread.new_pid = new_pid;
    break;
  case OP_INPUT:
    task->thread.request.u.input_request.pid = getpid();
    down(&input_sem);
    input_task = task;
    usr1_and_wait(get_main_pid());
    input_task = NULL;
    up(&input_sem);
    break;
  case OP_FORK:
    new_pid = start_fork_tramp(task->thread.request.u.fork.regs,
			       task->thread.request.u.fork.sigstack,
			       task->thread.request.u.fork.tramp_stack);
    task->thread.request.u.fork.pid = new_pid;
    break;
  default:
    panic("Bad op in do_proc_op");
    break;
  }
  task->thread.request.op = OP_NONE;
  return(op);
}

unsigned long stack_sp(unsigned long page)
{
  return(page + PAGE_SIZE - sizeof(void *));
}

int current_pid(void *t)
{
  struct task_struct *task;

  if(t == NULL) task = current;
  else task = t;
  return(task->pid);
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

unsigned long *fork_regs(void *task)
{
  return(((struct task_struct *) task)->thread.request.u.fork.regs);
}

int page_size(void)
{
  return(PAGE_SIZE);
}

int get_input_request(void *t, int *fd_out, 
		      void (**proc_out)(int), int *pid_out)
{
  struct task_struct *task;
  int op;

  task = t;
  op = task->thread.request.u.input_request.op;
  *pid_out = -1;
  if(op == INPUT_NEW_FD){
    *fd_out = task->thread.request.u.input_request.fd;
    *proc_out = task->thread.request.u.input_request.proc;
    *pid_out = task->thread.request.u.input_request.pid;
  }
  task->thread.request.op = OP_NONE;
  task->thread.request.u.input_request.op = INPUT_NONE;
  return(op);
}

static unsigned long input_mask = 0;
static spinlock_t input_mask_lock = SPIN_LOCK_UNLOCKED;

void input_notify(int index)
{
  mark_bh(CONSOLE_BH);
  spin_lock(&input_mask_lock);
  input_mask |= (1 << index);
  spin_unlock(&input_mask_lock);
}

void input_handler(void)
{
  int i;
  unsigned long mask;

  spin_lock(&input_mask_lock);
  mask = input_mask;
  input_mask = 0;
  spin_unlock(&input_mask_lock);
  for(i=0;i<sizeof(mask) * 8;i++){
    if(mask & (1 << i)){
      (*reg_fd[i].proc)(reg_fd[i].fd);
    }
  }
}

char *current_comm(void)
{
  return(current->comm);
}

void *current_sigstack(void *t)
{
  struct task_struct *task;

  if(t == NULL) task = current;
  else task = t;
  return((void *) task->thread.kernel_stack);
}

unsigned long forced_fault(void)
{
  unsigned long ret;

  ret = current->thread.forced_fault;
  current->thread.forced_fault = 0;
  return(ret);
}

void set_forced_fault(void *task, unsigned long addr)
{
  ((struct task_struct *) task)->thread.forced_fault = addr;
}

char *current_cmd(void)
{
  return("(Unknown)");
#ifdef notdef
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
#endif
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
