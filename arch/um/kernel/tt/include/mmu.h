/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __TT_MMU_H
#define __TT_MMU_H

#include "linux/sched.h"

struct mmu_context_tt {
};

static inline void release_segments_tt(struct mm_struct *mm)
{
}

static inline void copy_segments_tt(struct task_struct *p, 
				    struct mm_struct *new_mm)
{
}

static inline int init_new_context_tt(struct task_struct *task, 
				      struct mm_struct *mm)
{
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
