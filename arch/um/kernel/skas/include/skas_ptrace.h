/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __SKAS_PTRACE_H
#define __SKAS_PTRACE_H

struct ptrace_faultinfo {
	int is_write;
	unsigned long addr;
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

struct ptrace_ldt {
	int func;
  	void *ptr;
	unsigned long bytecount;
};

#define PTRACE_FAULTINFO 42
#define PTRACE_SIGPENDING 43
#define PTRACE_MMAP 44
#define PTRACE_MUNMAP 45
#define PTRACE_MPROTECT 46
#define PTRACE_LDT 47
#define PTRACE_JOIN_MM 48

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
