/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __MODE_TT_H__
#define __MODE_TT_H__

#include "syscall_user.h"

extern int tracer(int (*init_proc)(void *), void *sp);
extern void *_switch_to_tt(void *prev, void *next);

#define MODE_TT_HANDLERS \
	[ SIGUSR2 ] { handler :		syscall_handler, \
		      is_irq :		0 }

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
