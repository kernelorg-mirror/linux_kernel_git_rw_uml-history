#ifndef __UM_MMU_CONTEXT_H
#define __UM_MMU_CONTEXT_H

#include "linux/sched.h"

#define CHANGES_PAGES(c) (sizeof((c)->pages) / sizeof((c)->pages[0]))
#define CHANGES_PAGE(c, n) ((c)->pages[(n) % CHANGES_PAGES(c)])
#define ADD_CHANGE(c, p) (CHANGES_PAGE(c, (c)->count++) = (p))

struct mm_changes {
	int count;
	int barrier;
	unsigned long pages[(PAGE_SIZE - 2*sizeof(int))/sizeof(unsigned long)];
};

#define init_new_context(task, mm) do ; while(0)
#define get_mmu_context(task) do ; while(0)
#define activate_context(tsk) do ; while(0)
#define destroy_context(mm) do ; while(0)

extern void activate_mm(struct mm_struct *old, struct mm_struct *new);
extern void switch_mm(struct mm_struct *prev, struct mm_struct *next, 
		      struct task_struct *tsk, unsigned cpu);

static inline void enter_lazy_tlb(struct mm_struct *mm, 
				  struct task_struct *tsk, unsigned cpu)
{
}

#endif
