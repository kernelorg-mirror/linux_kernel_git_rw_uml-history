/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "linux/unistd.h"
#include "linux/stddef.h"
#include "linux/spinlock.h"
#include "linux/sched.h"
#include <linux/module.h>
#include "asm/param.h"
#include "asm/current.h"
#include "kern_util.h"
#include "user_util.h"

extern rwlock_t xtime_lock;

extern struct timeval xtime;

int ntimers = 0;
int blocked_timers = 0;

void timer_handler(int signal)
{
	struct pt_regs regs;

	ntimers++;
	block_signals(current);
	regs.user_mode = set_user_thread(NULL, 0, 0);
	if(regs.user_mode){
		current->thread.finishing_trap = 1;
		fill_in_regs(process_state(current, NULL, NULL), (void *) (&signal + 1));
	}
	while(blocked_timers){
		do_timer(&regs);
		blocked_timers--;
	}
	do_timer(&regs);
	do_bh();
	write_lock(&xtime_lock);
	gettimeofday(&xtime, NULL);
	write_unlock(&xtime_lock);
	unblock_signals(current);
	change_sig(SIGUSR1, 1);
	if(regs.user_mode && current->need_resched) schedule();
	if((current->thread.npending == 0) && regs.user_mode)
		do_signal(current, NULL, NULL, NULL);
	change_sig(SIGUSR1, 0);
	set_user_thread(current, regs.user_mode, 0);
}

void block_signals(void *t)
{
	struct task_struct *task;

	if(t == NULL) task = current;
	else task = t;
	task->thread.block_sigs = 1;
}

void unblock_signals(void *t)
{
	struct task_struct *task;

	if(t == NULL) task = current;
	else task = t;
	task->thread.block_sigs = 0;
}

int sigs_blocked(void *task)
{
	return(((struct task_struct *) task)->thread.block_sigs);
}

int set_signals(void *t, int block)
{
	struct task_struct *task;
	int ret;

	task = t;
	ret = task->thread.block_sigs;
	task->thread.block_sigs = block;
	return(ret);
}

int hz(void)
{
	return(HZ);
}

EXPORT_SYMBOL(set_signals);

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
