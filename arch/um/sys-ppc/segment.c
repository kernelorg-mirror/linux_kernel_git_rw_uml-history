/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "linux/sched.h"
#include "linux/mm.h"
#include "asm/mmu_context.h"

void release_segments(struct mm_struct *mm)
{
}

void activate_mm(struct mm_struct *old_mm, struct mm_struct *new_mm)
{
    // FIXME: work out what we need to do here.
//	new_mm->context.segments = 0;
}

void copy_segments(struct task_struct *p, struct mm_struct *new_mm)
{
	activate_mm(p->mm, new_mm);
	p->thread.mm_changes = 0;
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
