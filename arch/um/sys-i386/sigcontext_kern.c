/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "asm/uaccess.h"
#include "asm/signal.h"
#include "sigcontext.h"

int copy_sigmask_from_user(sigset_t *mask, void *sc, 
			   struct arch_signal_context *arch)
{
	int err = 0;

	err |= copy_from_user(&mask->sig[0], arch->extrasigs, 
			      sizeof(arch->extrasigs));
	if(sc != NULL)
		err |= copy_from_user(&mask->sig[0], sc_sigmask(sc), 
				      sizeof(mask->sig[0]));
	return(err);
}

int copy_sigmask_to_user(sigset_t *mask, void *sc, 
			 struct arch_signal_context *arch)
{
	int err = 0;

	if(sc != NULL)
		err |= copy_to_user(sc_sigmask(sc), &mask->sig[0], 
				    sizeof(mask->sig[0]));
	err |= copy_to_user(arch->extrasigs, &mask->sig[0], 
			    sizeof(arch->extrasigs));
	return(err);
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
