/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <stdlib.h>
#include <signal.h>
#include "user_util.h"
#include "user.h"

static void change_signals(int type)
{
	sigset_t mask;

	sigemptyset(&mask);
	sigaddset(&mask, SIGVTALRM);
	sigaddset(&mask, SIGALRM);
	sigaddset(&mask, SIGIO);
	if(sigprocmask(type, &mask, NULL) < 0)
		panic("Failed to change signal mask");
}

void block_signals(void)
{
	change_signals(SIG_BLOCK);
}

void unblock_signals(void)
{
	change_signals(SIG_UNBLOCK);
}

#define SIGIO_BIT 0
#define SIGVTALRM_BIT 1

static int block_mask(sigset_t *mask)
{
	int sigs;

	sigs = sigismember(mask, SIGIO) << SIGIO_BIT;
	sigs |= sigismember(mask, SIGVTALRM) << SIGVTALRM_BIT;
	sigs |= sigismember(mask, SIGALRM) << SIGVTALRM_BIT;
	return(sigs);
}

int set_signals(int disable)
{
	sigset_t mask, unmask, old;

	sigemptyset(&mask);
	sigemptyset(&unmask);
	if(disable & (1 << SIGIO_BIT)) sigaddset(&mask, SIGIO);
	else sigaddset(&unmask, SIGIO);
	if(disable & (1 << SIGVTALRM_BIT)){
		sigaddset(&mask, SIGVTALRM);
		sigaddset(&mask, SIGALRM);
	}
	else {
		sigaddset(&unmask, SIGVTALRM);
		sigaddset(&unmask, SIGALRM);
	}
	if(sigprocmask(SIG_BLOCK, &mask, &old) < 0)
		panic("Failed to change signal mask");
	if(sigprocmask(SIG_UNBLOCK, &unmask, NULL) < 0)
		panic("Failed to change signal mask");
	return(block_mask(&old));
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
