#ifndef _UM_UNISTD_H_
#define _UM_UNISTD_H_

extern void start_kernel(void);
extern int idle(void);
extern int um_execve(char *file, char **argv, char **env);
#define execve(file, argv, env) um_execve(file, argv, env)

extern long sys_open(const char *file, int flags, int mode);

static inline long open(const char *file, int flags, int mode) 
{
  return(sys_open(file, flags, mode));
}

extern int sys_dup(unsigned int fd);

static inline int dup(unsigned int fd)
{
  return(sys_dup(fd));
}

#ifdef __KERNEL_SYSCALLS__
#define __SAVE_KERNEL_SYSCALLS__ __KERNEL_SYSCALLS__
#endif

#undef __KERNEL_SYSCALLS__

#include "asm/arch/unistd.h"

#ifdef __SAVE_KERNEL_SYSCALLS__
#define __KERNEL_SYSCALLS__ __SAVE_KERNEL_SYSCALLS__
#endif

#endif
