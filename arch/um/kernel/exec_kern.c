#include "linux/malloc.h"
#include "linux/smp_lock.h"
#include "asm/ptrace.h"
#include "asm/pgtable.h"
#include "asm/pgalloc.h"
#include "user_util.h"
#include "kern_util.h"
#include "kern.h"

extern struct mm_struct kernel_maps;

static void add_kernel_vma(struct task_struct *task)
{
  struct vm_area_struct *vma, *new;

  if(task->mm != init_task.mm){
    for(vma = kernel_maps.mmap;vma != NULL;vma = vma->vm_next){
      new = kmem_cache_alloc(vm_area_cachep, SLAB_KERNEL);
      if(!new) panic("No memory in add_kernel_vma");
      *new = *vma;
      new->vm_next = NULL;
      new->vm_flags |= VM_LOCKED;
      new->vm_avl_height = 0;
      new->vm_avl_left = NULL;
      new->vm_avl_right = NULL;
      new->vm_next_share = NULL;
      new->vm_pprev_share = NULL;
      if(new->vm_file != NULL) atomic_inc(&new->vm_file->f_count);
      insert_vm_struct(task->mm, new);
    }
  }
}

struct vm_area_struct last_checked_vma;

static void check_vma(unsigned long addr)
{
  struct vm_area_struct *vma;

  vma = find_vma(current->mm, addr);
  if(vma != NULL) last_checked_vma = *vma;
  if((vma == NULL) || (vma->vm_start > addr)) force_sigbus();
}

void start_thread(struct pt_regs * regs, unsigned long eip, unsigned long esp)
{
  check_vma(current->mm->brk - 1);
  check_vma(eip);
  current->addr_limit.seg = STACK_TOP;
  current->thread.starting_exec = 0;
  add_kernel_vma(current);
  flush_tlb_mm(current->mm);
  if(current->thread.signal_stack == 0){
    current->thread.signal_stack = alloc_new_stack();
    set_sigstack((void *) current->thread.signal_stack, SIGSEGV, 
		 user_segv_handler, 1, 0, SIGVTALRM);
  }
  else set_signal_handler(SIGSEGV, user_segv_handler);
  set_sigstack(NULL, SIGUSR2, syscall_handler, 0, 1, -1);
  memset((void *) (esp & PAGE_MASK), 0, (esp & ~PAGE_MASK) - sizeof(void *));
  current->thread.request.op = OP_EXEC;
  current->thread.request.u.exec.ip = eip;
  current->thread.request.u.exec.sp = esp;
  usr1_pid(getpid());
}

void kern_finish_exec(unsigned long ip, unsigned long sp, int pid)
{
  set_tracing(1);
  finish_exec(pid, ip, sp);
}

static int execve1(char *file, char **argv, char **env)
{
  int pid, error;

  pid = current->thread.extern_pid;
  error = do_execve(file, argv, env, NULL);
  if (error == 0){
    current->flags &= ~PF_DTRACE;
    set_cmdline(current_cmd());
  }
  return(error);
}

int um_execve(char *file, char **argv, char **env)
{
  execve1(file, argv, env);
  return(-1);
}

int sys_execve(char *file, char **argv, char **env)
{
  int error;
  char *filename;

  lock_kernel();
  filename = getname((char *) file);
  error = PTR_ERR(filename);
  if (IS_ERR(filename)) goto out;
  error = execve1(filename, argv, env);
  putname(filename);
out:
  unlock_kernel();
  return(error);
}
