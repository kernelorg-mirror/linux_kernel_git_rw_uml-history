/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "linux/list.h"
#include "linux/spinlock.h"
#include "linux/slab.h"
#include "asm/segment.h"
#include "asm/mmu.h"

spinlock_t mmu_lock = SPIN_LOCK_UNLOCKED;

void release_segments_skas(struct mm_struct *mm)
{
	struct task_struct *p;
	struct thread_mmu *tmmu;
	struct mmu_context_skas *mmu = &mm->context.skas;
	struct list_head *ele, *next;

	spin_lock(&mmu_lock);
	
	list_for_each_safe(ele, next, &mmu->task_list){
		tmmu = list_entry(ele, struct thread_mmu, list);
		p = tmmu->task;
		p->thread.mode.skas.mmu = NULL;
		list_del(ele);
		kfree(ele);
	}

	spin_unlock(&mmu_lock);
}

int init_new_context_skas(struct task_struct *task, struct mm_struct *mm)
{
	INIT_LIST_HEAD(&mm->context.skas.task_list);
	return(0);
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
