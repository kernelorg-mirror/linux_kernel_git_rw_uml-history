/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "linux/sched.h"

void store_syscall(void *t, int syscall, unsigned long arg1, 
		   unsigned long arg2, unsigned long arg3, unsigned long arg4, 
		   unsigned long arg5, unsigned long arg6)
{
	struct task_struct *task;

	if(t == NULL) task = current;
	else task = t;
	task->thread.syscall.id = syscall;
	task->thread.syscall.args[0] = arg1;
	task->thread.syscall.args[1] = arg2;
	task->thread.syscall.args[2] = arg3;
	task->thread.syscall.args[3] = arg4;
	task->thread.syscall.args[4] = arg5;
	task->thread.syscall.args[5] = arg6;
}

void set_syscall_result(void *t, int result, int again)
{
	struct task_struct *task;

	if(t == NULL) task = current;
	else task = t;
	if(task->thread.syscall.have_result)
		panic("Already have result in set_syscall_result");
	task->thread.syscall.result = result;
	task->thread.syscall.again = again;
	task->thread.syscall.have_result = 1;
}

int have_syscall_result(void *t, long *result_out, int *again_out)
{
	struct task_struct *task;

	task = t;
	if(task->thread.syscall.have_result){
		task->thread.syscall.have_result = 0;
		*result_out = task->thread.syscall.result;
		*again_out = task->thread.syscall.again;
		return(1);
	}
	else return(0);
}

void set_have_result(void *t)
{
	struct task_struct *task;

	if(t == NULL) task = current;
	else task = t;
	task->thread.syscall.have_result = 1;
}

int current_syscall(void *t, unsigned long *args_out)
{
	struct task_struct *task;

	if(t == NULL) task = current;
	else task = t;
	args_out[0] = task->thread.syscall.args[0];
	args_out[1] = task->thread.syscall.args[1];
	args_out[2] = task->thread.syscall.args[2];
	args_out[3] = task->thread.syscall.args[3];
	args_out[4] = task->thread.syscall.args[4];
	args_out[5] = task->thread.syscall.args[5];
	return(task->thread.syscall.id);
}

int redoing_syscall(void *t, unsigned long *args_out, long *result_out)
{
	struct task_struct *task;

	task = t;
	if(task->thread.syscall.again == 0) return(-1);
	*result_out = task->thread.syscall.result;
	return(current_syscall(task, args_out));
}

spinlock_t syscall_lock = SPIN_LOCK_UNLOCKED;

void lock_syscall(void)
{
	spin_lock(&syscall_lock);
}

void unlock_syscall(void)
{
	spin_unlock(&syscall_lock);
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
