/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __SKAS_MMU_H
#define __SKAS_MMU_H

#include "linux/sched.h"
#include "linux/list.h"
#include "linux/spinlock.h"

extern spinlock_t mmu_lock;

struct mmu_context_skas {
	struct list_head task_list;
};

struct thread_mmu {
	struct list_head list;
	struct task_struct *task;
};

extern void release_segments_skas(struct mm_struct *mm);
extern void copy_segments_skas(struct task_struct *p, 
			       struct mm_struct *new_mm);
extern int init_new_context_skas(struct task_struct *task, 
				 struct mm_struct *mm);
extern struct thread_mmu *alloc_thread_mmu(struct task_struct *task);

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
