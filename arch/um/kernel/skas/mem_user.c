/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <errno.h>
#include <sys/mman.h>
#include <sys/ptrace.h>
#include "mem_user.h"
#include "user.h"

#define PTRACE_FAULTINFO 10
#define PTRACE_SIGPENDING 11
#define PTRACE_MMAP 20
#define PTRACE_MUNMAP 21
#define PTRACE_MPROTECT 22

struct ptrace_mmap {
	unsigned long addr;
	unsigned long len;
	unsigned long prot;
	unsigned long flags;
	unsigned long fd;
	unsigned long offset;
};

struct ptrace_munmap {
	unsigned long addr;
	unsigned long len;	
};

struct ptrace_mprotect {
	unsigned long addr;
	unsigned long len;	
	unsigned long prot;	
};

void map(int pid, unsigned long virt, unsigned long phys, unsigned long len, 
	 int r, int w, int x)
{
	struct ptrace_mmap map;
	struct mem_region *region;
	int prot, err;

	prot = (r ? PROT_READ : 0) | (w ? PROT_WRITE : 0) | 
		(x ? PROT_EXEC : 0);
	region = phys_region(phys);

	map = ((struct ptrace_mmap) { addr :	virt,
				      len :	len,
				      prot :	prot,
				      flags :	MAP_SHARED | MAP_FIXED,
				      fd :	region->fd,
				      offset :	phys_offset(phys) });
	err = ptrace(PTRACE_MMAP, pid, 0, &map);
	if(err < 0) 
		printk("map : PTRACE_MMAP failed, errno = %d\n", errno);
}

int unmap(int pid, void *addr, int len)
{
	struct ptrace_munmap unmap = ((struct ptrace_munmap) 
				      { addr :	(unsigned long) addr,
					len :	len });
	int err;

	err = ptrace(PTRACE_MUNMAP, pid, 0, &unmap);
	if(err < 0) return(-errno);
	else return(err);
}

int protect(int pid, unsigned long addr, unsigned long len, int r, int w, 
	    int x, int must_succeed)
{
	struct ptrace_mprotect protect;
	int prot, err;

	prot = (r ? PROT_READ : 0) | (w ? PROT_WRITE : 0) | 
		(x ? PROT_EXEC : 0);

	protect = ((struct ptrace_mprotect) { addr :	addr,
					      len :	len,
					      prot :	prot });
	err = ptrace(PTRACE_MUNMAP, pid, 0, &protect);
	if(err < 0){
		if(must_succeed)
			panic("protect failed, errno = %d", errno);
		return(-errno);
	}
	else return(err);
}

void before_mem_skas(void)
{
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
