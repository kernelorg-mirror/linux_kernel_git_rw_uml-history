#include "linux/kernel.h"
#include "linux/sched.h"
#include "linux/mm.h"
#include "asm/semaphore.h"
#include "asm/pgtable.h"
#include "asm/pgalloc.h"
#include "asm/a.out.h"
#include "user_util.h"
#include "kern_util.h"

extern int nsyscalls;

extern int nsegfaults;

void segv(unsigned long address, int is_write)
{
  struct mm_struct *mm = current->mm;
  struct vm_area_struct *vma;
  pgd_t *pgd;
  pmd_t *pmd;
  unsigned long page;
  static unsigned long last_address = 0;
  static int last_is_write = 0, last_nsyscalls;
  static struct task_struct *last_task = NULL;

  if((address == last_address) && (last_is_write == is_write) && 
     (last_task == current) && (last_nsyscalls == nsyscalls)){
    KERN_UNTESTED();
  }
  if((address & PAGE_MASK) == init_task.thread.kernel_stack_page){
    KERN_UNTESTED();
  }
  last_address = address;
  last_is_write = is_write;
  last_task = current;
  last_nsyscalls = nsyscalls;
  down(&mm->mmap_sem);
  vma = find_vma(mm, address);
  if(!vma) panic("No vma in segv");
  if((vma->vm_start > address) && (vma->vm_flags != VM_STACK_FLAGS))
    panic("Bogus address in segv");
  page = address & PAGE_MASK;
  pgd = pgd_offset(mm, page);
  pmd = pmd_offset(pgd, page);
  if(starting_exec && pmd_present(*pmd) && 
     pte_present(*pte_offset(pmd, page))){
    up(&mm->mmap_sem);
    flush_tlb_range(mm, page, page + PAGE_SIZE);
    return;
  }
  if((vma->vm_flags == VM_STACK_FLAGS) && (vma->vm_start > page))
    vma->vm_start = page;
  handle_mm_fault(current, vma, address, is_write);
  flush_tlb_range(mm, page, page + PAGE_SIZE);
  up(&mm->mmap_sem);
}

void trap_init(void)
{
}

void flush_thread(void)
{
#ifdef notdef
  usr1_pid(getpid());
  KERN_UNTESTED();
#endif
  flush_tlb_all();
  starting_exec = 1;
}
