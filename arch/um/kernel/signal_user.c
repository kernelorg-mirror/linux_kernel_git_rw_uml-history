/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <stdlib.h>
#include <signal.h>
#include "user_util.h"
#include "user.h"

/* XXX These need to be per-cpu */

static sigset_t none_mask;
static sigset_t handled_mask;

unsigned long save_sigmask(void)
{
	sigset_t current_mask;

	sigprocmask(SIG_BLOCK, &none_mask, &current_mask);
	/* XXX Yuck */
	return(current_mask.__val[0]);
}

void restore_sigmask(unsigned long flags)
{
	sigset_t current_mask;

	sigemptyset(&current_mask);
	current_mask.__val[0] = flags;
	sigprocmask(SIG_SETMASK, &current_mask, NULL);
}

void signal_init(void)
{
	sigemptyset(&none_mask);
	sigprocmask(SIG_SETMASK, &none_mask, &handled_mask);
}

void *add_signal_handler(int sig, void (*handler)(int))
{
	void *old;

	if(sig > 8 * sizeof(int)) panic("signal number >= %d", 8 * sizeof(int));
	sigaddset(&handled_mask, sig);
	old = signal(sig, handler);
	if(old < 0) return(old);
	else return(0);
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
