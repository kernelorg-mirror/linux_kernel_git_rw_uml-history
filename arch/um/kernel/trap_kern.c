#include "linux/kernel.h"
#include "linux/sched.h"
#include "linux/mm.h"
#include "linux/spinlock.h"
#include "asm/semaphore.h"
#include "asm/pgtable.h"
#include "asm/pgalloc.h"
#include "asm/a.out.h"
#include "user_util.h"
#include "kern_util.h"

extern int nsyscalls;

void segv(unsigned long address, unsigned long ip, int is_write)
{
  struct mm_struct *mm = current->mm;
  struct vm_area_struct *vma;
  pgd_t *pgd;
  pmd_t *pmd;
  pte_t *pte;
  unsigned long page;
  int n;
  static unsigned long last_address = 0;
  static int last_is_write = 0, last_nsyscalls;
  static struct task_struct *last_task = NULL;

  if((address != ip) && (address == last_address) && 
     (last_is_write == is_write) && (last_task == current) &&
     (last_nsyscalls == nsyscalls)){
    KERN_UNTESTED();
  }
#ifdef notdef
  if(!strcmp(current->comm, "K15httpd") && (current->thread.nsyscalls > 300) &&
     (address == 0x40103cc0)){
    printk("K15httpd segfaulting at 0x%p\n", address);
    KERN_UNTESTED();
  }
#endif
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
  if(current->thread.starting_exec && pmd_present(*pmd) && 
     pte_present(*pte_offset(pmd, page))){
    up(&mm->mmap_sem);
    flush_tlb_range(mm, page, page + PAGE_SIZE);
    return;
  }
  if(((vma->vm_flags & VM_GROWSDOWN) != 0) && (vma->vm_start > page)){
    if(expand_stack(vma, address)) panic("expand_stack failed");
  }
  do {
    if((n = handle_mm_fault(current, vma, address, is_write)) <= 0){
      printk("handle_mm_fault returned %d\n", n);
      force_sigbus();
    }
    pte = pte_offset(pmd, page);
  } while(is_write && (n > 0) && !pte_write(*pte));
  if(is_write && !pte_write(*pte)) panic("page not writeable");
  if(!is_write && !pte_present(*pte)){
    printk("Page disappeared while handling fault");
    force_sigbus();
  }
  flush_tlb_range(mm, page, page + PAGE_SIZE);
  up(&mm->mmap_sem);
}

void trap_init(void)
{
}

void flush_thread(void)
{
  flush_tlb_all();
  current->thread.starting_exec = 1;
}

spinlock_t trap_lock = SPIN_LOCK_UNLOCKED;

void lock_trap(void)
{
  spin_lock(&trap_lock);
}

void unlock_trap(void)
{
  spin_unlock(&trap_lock);
}

