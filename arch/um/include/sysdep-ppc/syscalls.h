/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "kern_util.h"  // FIXME: syscall_handler_t may move to a different .h

extern syscall_handler_t old_mmap;

#define ARCH_SYSCALLS \
	[ __NR_mmap ] = old_mmap,

#define LAST_SYSCALL __NR_fstat64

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
