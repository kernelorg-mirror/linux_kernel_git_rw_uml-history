#ifndef __UM_CURRENT_H
#define __UM_CURRENT_H

struct task_struct;

#ifdef __SMP__
extern struct task_struct *current_task[];

#define CURRENT_TASK(dummy) (((unsigned long) &dummy) & (PAGE_MASK << 1))

#define current ({ int dummy; (struct task_struct *) CURRENT_TASK(dummy); })

#else

extern struct task_struct *current_task;
#define current current_task

#endif

#define user_mode(regs) ((current)->thread.tracing)

#endif
