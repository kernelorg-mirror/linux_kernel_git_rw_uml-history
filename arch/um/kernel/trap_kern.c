/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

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

unsigned long segv(unsigned long address, unsigned long ip, int is_write, 
		   int is_user)
{
	struct mm_struct *mm = current->mm;
	struct vm_area_struct *vma;
	struct siginfo si;
	pgd_t *pgd;
	pmd_t *pmd;
	pte_t *pte;
	unsigned long page;
	int ok;
	static unsigned long last_address = 0;
	static int last_is_write = 0, last_nsyscalls;
	static struct task_struct *last_task = NULL;

	if(mm == NULL) panic("Segfault with no mm");
	if(address == 4) panic("Segfault on 4");
	if((address != ip) && (address == last_address) && 
	   (last_is_write == is_write) && (last_task == current) &&
	   (last_nsyscalls == nsyscalls)){
		panic("Double fault on 0x%lx - panicing because it wasn't "
		      "fixed the first time\n", address);
	}
	down(&mm->mmap_sem);
	vma = find_vma(mm, address);
	ok = 1;
	if(!vma) ok = 0;
	else if(vma->vm_start > address){
		if(((vma->vm_flags & VM_STACK_FLAGS) != VM_STACK_FLAGS) ||
		   expand_stack(vma, address))
			ok = 0;
	}
	if(!ok){
		if(current->thread.fault_addr != NULL){
			unsigned long new_ip = 
				(unsigned long) current->thread.fault_addr;
			printk("pid %d (%s) - segv changing ip to 0x%lx for "
			       "address 0x%lx\n", current->pid, current->comm,
			       new_ip, address);
			current->thread.fault_addr = (void *) address;
			up(&mm->mmap_sem);
			return(new_ip);
		}
		if(!is_user) 
			panic("Kernel mode fault at addr 0x%lx, ip 0x%lx", 
			      address, ip);
		printk("process %d (%s) segfaulted at address 0x%lx, "
		       "ip = 0x%lx\n", current->pid, current->comm, address, 
		       ip);
		si.si_signo = SIGSEGV;
		si.si_code = SEGV_ACCERR;
		si.si_addr = (void *) address;
		current->thread.cr2 = address;
		current->thread.err = is_write;
		force_sig_info(SIGSEGV, &si, current);
		up(&mm->mmap_sem);
		return(0);
	}
	last_address = address;
	last_is_write = is_write;
	last_task = current;
	last_nsyscalls = nsyscalls;
	page = address & PAGE_MASK;
	pgd = pgd_offset(mm, page);
	pmd = pmd_offset(pgd, page);
	if(current->thread.starting_exec && pmd_present(*pmd) && 
	   pte_present(*pte_offset(pmd, page))){
		up(&mm->mmap_sem);
		flush_tlb_range(mm, page, page + PAGE_SIZE);
		return(0);
	}
	do {
		switch (handle_mm_fault(mm, vma, address, is_write)) {
		case 1:
			current->min_flt++;
			break;
		case 2:
			current->maj_flt++;
			break;
		case 0:
			up(&mm->mmap_sem);
			force_sigbus();
			return(0);
		default:
			up(&mm->mmap_sem);
			force_sig(SIGBUS, current);
			return(0);
		}
		pte = pte_offset(pmd, page);
	} while(is_write && !pte_write(*pte));
	if(is_write && !pte_write(*pte)) panic("page not writeable");
	if(!is_write && !pte_present(*pte)){
		printk("Page disappeared while handling fault");
		force_sigbus();
	}
	flush_tlb_page(vma, page);
	up(&mm->mmap_sem);
	return(0);
}

void trap_init(void)
{
}

void flush_thread(void)
{
	flush_tlb_all();
	current->thread.starting_exec = 1;
	current->thread.mm_changes = 0;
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

/*
 * Overrides for Emacs so that we follow Linus's tabbing style.
 * Emacs will notice this stuff at the end of the file and automatically
 * adjust the settings for this buffer only.  This must remain at the end
 * of the file.
 * ---------------------------------------------------------------------------
 * Local variables:
 * c-file-style: "linux"
 * End:
 */
