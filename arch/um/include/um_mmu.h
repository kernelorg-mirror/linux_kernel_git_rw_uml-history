/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __ARCH_UM_MMU_H
#define __ARCH_UM_MMU_H

#include "linux/config.h"
#include "linux/sched.h"
#include "choose-mode.h"

#ifdef CONFIG_MODE_TT
#include "../kernel/tt/include/mmu.h"
#endif

#ifdef CONFIG_MODE_SKAS
#include "../kernel/skas/include/mmu.h"
#endif

typedef union {
#ifdef CONFIG_MODE_TT
	struct mmu_context_tt tt;
#endif
#ifdef CONFIG_MODE_SKAS
	struct mmu_context_skas skas;
#endif
} mm_context_t;

static inline void release_segments(struct mm_struct *mm)
{
	CHOOSE_MODE_PROC(release_segments_tt, release_segments_skas, mm);
}

static inline int init_new_context(struct task_struct *task, 
				   struct mm_struct *mm)
{
	return(CHOOSE_MODE_PROC(init_new_context_tt, init_new_context_skas, 
				task, mm));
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
