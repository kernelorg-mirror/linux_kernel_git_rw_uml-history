/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "linux/kernel.h"
#include "asm/current.h"
#include "asm/page.h"
#include "asm/signal.h"
#include "asm/ptrace.h"
#include "asm/uaccess.h"
#include "tlb.h"
#include "skas.h"
#include "mmu.h"
#include "os.h"

void flush_thread_skas(void)
{
	struct thread_mmu *mmu;
	int pid;

	mmu = current->thread.mode.skas.mmu;

	spin_lock(&mmu_lock);
	if(mmu == NULL){
		mmu = alloc_thread_mmu(current);
		if(mmu == NULL)
			do_exit(SIGKILL);
	}
	else {
		list_del_init(&mmu->list);
		os_kill_process(current->thread.extern_pid, 1);
		current->thread.extern_pid = -1;
	}

	list_add(&mmu->list, &current->mm->context.skas.task_list);
	spin_unlock(&mmu_lock);

	if(current->thread.extern_pid == -1){
		pid = user_thread(current->thread.kernel_stack + PAGE_SIZE,
				  0);
		if(pid < 0)
			do_exit(SIGKILL);
		current->thread.extern_pid = pid;
	}

	force_flush_all();
}

void start_thread_skas(struct pt_regs *regs, unsigned long eip, 
		       unsigned long esp)
{
	set_fs(USER_DS);
        PT_REGS_IP(regs) = eip;
	PT_REGS_SP(regs) = esp;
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
