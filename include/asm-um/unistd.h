#ifndef _UM_UNISTD_H_
#define _UM_UNISTD_H_

#include "linux/types.h"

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

static inline long dup(unsigned int fd)
{
  return(sys_dup(fd));
}

extern long sys_close(unsigned int fd);

static inline long um_close(unsigned int fd)
{
  return(sys_close(fd));
}

#define close(fd) um_close(fd)

extern long sys_waitpid(pid_t pid, unsigned int * stat_addr, int options);

static inline long waitpid(pid_t pid, unsigned int * stat_addr, int options)
{
  return(sys_waitpid(pid, stat_addr, options));
}

static inline pid_t wait(int * wait_stat)
{
	return waitpid(-1,wait_stat,0);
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
