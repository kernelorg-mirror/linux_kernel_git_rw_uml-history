/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __SKAS_MMU_CONTEXT_H
#define __SKAS_MMU_CONTEXT_H

#include "linux/sched.h"

static inline int init_new_context_skas(struct task_struct *task, 
					struct mm_struct *mm)
{
	mm->context.skas.task = task;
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
