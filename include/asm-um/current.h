#ifndef __UM_CURRENT_H
#define __UM_CURRENT_H

struct task_struct;

extern struct task_struct *current_task;

#define current current_task

#define user_mode(regs) ((current) ? (current)->thread.tracing : 0)

#endif
