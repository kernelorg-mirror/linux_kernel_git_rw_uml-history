#ifndef __KERN_H__
#define __KERN_H__

#include "linux/sched.h"

extern struct task_struct *get_task(int pid, int require);

extern int getpid(void);
extern int clone(int (*proc)(void *), void *sp, int flags, void *data);
extern int sleep(int);
extern int printf(char *fmt, ...);

#endif __KERN_H__
