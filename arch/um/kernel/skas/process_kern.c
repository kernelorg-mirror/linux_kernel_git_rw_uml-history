/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "linux/sched.h"
#include "linux/slab.h"
#include "kern_util.h"
#include "time_user.h"
#include "signal_user.h"
#include "skas.h"
#include "os.h"
#include "user_util.h"
#include "tlb.h"
#include "frame.h"
#include "kern.h"

int singlestepping_skas(void)
{
	int ret = current->ptrace & PT_DTRACE;

	current->ptrace &= ~PT_DTRACE;
	return(ret);
}

void *_switch_to_skas(void *prev, void *next)
{
	struct task_struct *from, *to;

	from = prev;
	to = next;

	/* XXX need to check runqueues[cpu].idle */
	if(current->pid == 0)
		switch_timers(0);

	to->thread.prev_sched = from;
	set_current(to);

	switch_threads(&from->thread.mode.skas.switch_buf, 
		       to->thread.mode.skas.switch_buf);

	if(current->pid == 0)
		switch_timers(1);

	return(current->thread.prev_sched);
}

extern void schedule_tail(struct task_struct *prev);

void new_thread_handler(int sig)
{
	int (*fn)(void *), n;
	void *arg;

	fn = current->thread.request.u.thread.proc;
	arg = current->thread.request.u.thread.arg;
	change_sig(SIGUSR1, 1);
	thread_wait(&current->thread.mode.skas.switch_buf, 
		    current->thread.mode.skas.fork_buf);

	if(current->thread.prev_sched != NULL)
		schedule_tail(current->thread.prev_sched);
	current->thread.prev_sched = NULL;

	n = run_kernel_thread(fn, arg, &current->thread.exec_buf);
	if(n == 1)
		userspace(current->thread.extern_pid, 
			  &current->thread.regs.regs);
	else if(n == 2)
		do_exit(0);
}

void new_thread_proc(void *stack, void (*handler)(int sig))
{
	init_new_thread_stack(stack, handler);
	os_usr1_process(os_getpid());
}

void release_thread_skas(struct task_struct *task)
{
}

void exit_thread_skas(void)
{
	spin_lock(&mmu_lock);
	if(current->thread.mode.skas.mmu != NULL){
		list_del(&current->thread.mode.skas.mmu->list);
		kfree(current->thread.mode.skas.mmu);
		current->thread.mode.skas.mmu = NULL;
	}
	spin_lock(&mmu_lock);

	os_kill_process(current->thread.extern_pid, 1);
}

void fork_handler(int sig)
{
	change_sig(SIGUSR1, 1);
	thread_wait(&current->thread.mode.skas.switch_buf, 
		    current->thread.mode.skas.fork_buf);
  	
	force_flush_all();
	if(current->thread.prev_sched != NULL)
		schedule_tail(current->thread.prev_sched);
	current->thread.prev_sched = NULL;
	unblock_signals();

	userspace(current->thread.extern_pid, &current->thread.regs.regs);
}

struct thread_mmu *alloc_thread_mmu(struct task_struct *task)
{
	struct thread_mmu *mmu;

	mmu = kmalloc(sizeof(*mmu), GFP_KERNEL);
	if(mmu == NULL)
		return(NULL);

	INIT_LIST_HEAD(&mmu->list);
	mmu->task = task;
	task->thread.mode.skas.mmu = mmu;
	return(mmu);
}

extern unsigned long exec_regs[];

int copy_thread_skas(int nr, unsigned long clone_flags, unsigned long sp,
		     unsigned long stack_top, struct task_struct * p, 
		     struct pt_regs *regs)
{
	struct thread_mmu *mmu;
  	void (*handler)(int);
  	int pid, ret, err, gs, new_gs;

	p->thread.mode.skas.mmu = NULL;
	if(current->thread.forking){
		new_gs = current->thread.regs.regs.mode.skas.regs[10];
		asm("movw %%gs, %0" : "=m" (gs));
		asm("movw %0, %%gs" : : "m" (*((short *) &new_gs)));
	  	pid = user_thread(p->thread.kernel_stack + PAGE_SIZE, 
				  clone_flags & CLONE_VM);
		asm("movw %0, %%gs" : : "m" (*((short *) &gs)));
		if(pid < 0)
		  	return(pid);
		p->thread.extern_pid = pid;

		if(clone_flags & CLONE_VM){
			err = ptrace(PTRACE_JOIN_MM, pid, 0, 
				     current->thread.extern_pid);
			if(err)
				panic("copy_thread_skas - PTRACE_JOIN_MM"
				      "failed\n");
		}

	  	memcpy(p->thread.regs.regs.mode.skas.regs, 
		       current->thread.regs.regs.mode.skas.regs, 
		       sizeof(p->thread.regs.regs.mode.skas.regs));
		REGS_SET_SYSCALL_RETURN(p->thread.regs.regs.mode.skas.regs, 0);
		if(sp != 0) REGS_SP(p->thread.regs.regs.mode.skas.regs) = sp;

		ret = -ENOMEM;
		mmu = alloc_thread_mmu(p);
		if(mmu == NULL) 
			goto out;

		spin_lock(&mmu_lock);
		list_add(&mmu->list, &p->mm->context.skas.task_list);
		spin_unlock(&mmu_lock);

		handler = fork_handler;
	}
	else {
	  	memcpy(p->thread.regs.regs.mode.skas.regs, exec_regs, 
		       sizeof(p->thread.regs.regs.mode.skas.regs));
                p->thread.request.u.thread = current->thread.request.u.thread;
		handler = new_thread_handler;
	}

	new_thread((void *) p->thread.kernel_stack, 
		   &p->thread.mode.skas.switch_buf, 
		   &p->thread.mode.skas.fork_buf, handler);
	ret = 0;
 out:
	return(ret);
}

void init_idle_skas(void)
{
	cpu_tasks[current->processor].pid = os_getpid();
}

extern void start_kernel(void);

static int start_kernel_proc(void *unused)
{
	int pid;

	block_signals();
	pid = os_getpid();

	cpu_tasks[0].pid = pid;
	cpu_tasks[0].task = current;
#ifdef CONFIG_SMP
 	cpu_online_map = 1;
#endif
	start_kernel();
	return(0);
}

int start_uml_skas(void)
{
	capture_signal_stack();

	init_new_thread_signals(1);
	idle_timer();

	init_task.thread.request.u.thread.proc = start_kernel_proc;
	init_task.thread.request.u.thread.arg = NULL;
	return(start_idle_thread((void *) init_task.thread.kernel_stack,
				 &init_task.thread.mode.skas.switch_buf,
				 &init_task.thread.mode.skas.fork_buf));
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
