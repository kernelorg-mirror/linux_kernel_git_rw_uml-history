/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __UML_SIGCONTEXT_KERN_H__
#define __UML_SIGCONTEXT_KERN_H__

#include "asm/signal.h"

extern int copy_sigmask_from_user(sigset_t *mask, void *sc, 
				  struct arch_signal_context *arch);
extern int copy_sigmask_to_user(sigset_t *mask, void *sc, 
				struct arch_signal_context *arch);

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
