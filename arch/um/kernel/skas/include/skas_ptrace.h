/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __SKAS_PTRACE_H
#define __SKAS_PTRACE_H

#define PTRACE_FAULTINFO 10
#define PTRACE_SIGPENDING 11
#define PTRACE_MMAP 20
#define PTRACE_MUNMAP 21
#define PTRACE_MPROTECT 22

struct faultinfo {
	unsigned long addr;
	int is_write;
};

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
