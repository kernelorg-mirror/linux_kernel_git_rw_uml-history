/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "linux/kernel.h"
#include "linux/sched.h"
#include "linux/mm.h"
#include "linux/spinlock.h"
#include "linux/config.h"
#include "asm/semaphore.h"
#include "asm/pgtable.h"
#include "asm/pgalloc.h"
#include "asm/a.out.h"
#include "user_util.h"
#include "kern_util.h"
#include "debug.h"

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
	if((address != ip) && (address == last_address) && 
	   (last_is_write == is_write) && (last_task == current) &&
	   (last_nsyscalls == nsyscalls) &&
	   (current->thread.fault_addr == NULL)){
		panic("Double fault on 0x%lx - panicing because it wasn't "
		      "fixed the first time\n", address);
	}
	last_address = address;
	last_is_write = is_write;
	last_task = current;
	last_nsyscalls = nsyscalls;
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

void trap_handler(int sig)
{
	int user_mode, restore = 0;

	user_mode = set_user_thread(NULL, 0, 0);
	change_sig(SIGUSR1, 1);
	unblock_signals();
	if(user_mode){
		restore = 1;
		fill_in_regs(process_state(NULL, NULL, NULL), &sig + 1);
	}
	force_sig(SIGTRAP, current);
	if(user_mode){
		interrupt_end();
		block_signals();
	}
	change_sig(SIGUSR1, 0);
	set_user_thread(NULL, user_mode, restore);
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

extern int xterm_pid;
extern int debugger_pid;

void signal_usr1(int sig)
{
#ifdef CONFIG_PT_PROXY
	if(debugger_pid == -1){
		debugger_pid = start_debugger(&xterm_pid, 0, 0);
		init_proxy(debugger_pid, 0, 0);
	}
#endif
}

#ifdef CONFIG_PT_PROXY

void debugger_signal(int status, pid_t pid)
{
	debugger_proxy(status, pid);
}

void child_signal(pid_t pid, int status)
{
	child_proxy(pid, status);
}

int init_ptrace_proxy(int idle_pid, int *xterm_pid_out, int startup, int stop)
{
	int pid, status;

	pid = start_debugger(xterm_pid_out, startup, stop);
 	if(pid < 0) return(-1);
	status = wait_for_stop(idle_pid, SIGSTOP, PTRACE_CONT);
	init_proxy(pid, 1, status);
	return(pid);
}

#else

void debugger_signal(int status, pid_t pid){ }
void child_signal(pid_t pid, int status){ }
int init_ptrace_proxy(int idle_pid, int *xterm_pid_out, int startup, int stop)
{
	printk("init_ptrace_proxy called when CONFIG_PT_PROXY is off\n");
	return(0);
}

#endif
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
