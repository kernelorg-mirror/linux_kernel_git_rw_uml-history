#ifndef __KERN_H__
#define __KERN_H__

#include "linux/sched.h"

extern struct task_struct *get_task(int pid, int require);

/* These are all user-mode things which are convenient to call directly
 * from kernel code and for which writing a wrapper is too much of a pain.
 * The regular include files can't be included because this file is included
 * only into kernel code, and user-space includes conflict with kernel
 * includes.
 */

extern int getpid(void);
extern int clone(int (*proc)(void *), void *sp, int flags, void *data);
extern int sleep(int);
extern int printf(char *fmt, ...);
extern char *strerror(int errnum);

#endif __KERN_H__
