/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "linux/stddef.h"
#include "linux/sys.h"
#include "linux/sched.h"
#include "linux/wait.h"
#include "linux/kernel.h"
#include "linux/smp_lock.h"
#include "linux/module.h"
#include "asm/signal.h"
#include "asm/uaccess.h"
#include "user_util.h"
#include "kern_util.h"
#include "kern.h"

EXPORT_SYMBOL(set_signals);

#define _S(nr) (1<<((nr)-1))

#define _BLOCKABLE (~(_S(SIGKILL) | _S(SIGSTOP)))

int deliver_signals(void *t, int altstack)
{
	struct task_struct *task;
	unsigned long handler;
	int signal;

	task = t;
	if(task->thread.npending == 0) panic("No signals in deliver_signals");
	if(altstack != (task->thread.signal.sp != 0)) return(0);
	signal = task->thread.signal.signal;
	handler = task->thread.signal.handler;
	task->thread.npending = 0;
	if(handler == 0) panic("NULL signal handler");
	signal_handler(task, handler, signal);
	sigdelsetmask(&task->thread.saved_sigs, ~_BLOCKABLE);
	spin_lock_irq(&task->sigmask_lock);
	task->blocked = task->thread.saved_sigs;
	recalc_sigpending(task);
	spin_unlock_irq(&task->sigmask_lock);  
	return(1);
}

/*
 * OK, we're invoking a handler
 */	
static int handle_signal(struct task_struct *task, unsigned long signr, 
			 struct k_sigaction *ka, sigset_t *oldset, 
			 unsigned long *error)
{
        __sighandler_t handler;
	sigset_t save;
        int ret = 0;

        if((error != NULL) && (*error != 0)){
		switch (*error) {
		case -ERESTARTNOHAND:
			*error = -EINTR;
			break;

		case -ERESTARTSYS:
			if (!(ka->sa.sa_flags & SA_RESTART)) {
				*error = -EINTR;
				break;
			}
			/* fallthrough */
		case -ERESTARTNOINTR:
			ret = 1;
			break;
		}
	}
	handler = ka->sa.sa_handler;

	save = *oldset;

	if (ka->sa.sa_flags & SA_ONESHOT)
		ka->sa.sa_handler = SIG_DFL;

	if (!(ka->sa.sa_flags & SA_NODEFER)) {
		spin_lock_irq(&task->sigmask_lock);
		sigorsets(&task->blocked,&current->blocked,&ka->sa.sa_mask);
		sigaddset(&task->blocked,signr);
		recalc_sigpending(task);
		spin_unlock_irq(&task->sigmask_lock);
	}

	if(task->thread.npending == 1) panic("Too many queued signals");
	task->thread.signal.signal = signr;
	task->thread.signal.sp = 0;
	if (ka->sa.sa_flags & SA_ONSTACK) {
		if (! on_sig_stack(UM_SP(&current->thread.process_regs)))
			task->thread.signal.sp = 
				current->sas_ss_sp + current->sas_ss_size;
	}

	task->thread.signal.handler = (unsigned long) handler;
	task->thread.npending = 1;
	task->thread.saved_sigs = save;

	return(ret);
}

extern int sys_wait4(pid_t pid,unsigned int * stat_addr, int options, 
		     struct rusage * ru);

/*
 * Note that 'init' is a special process: it doesn't get signals it doesn't
 * want to handle. Thus you cannot kill init even with a SIGKILL even by
 * mistake.
 *
 * Note that we go through the signals twice: once to check the signals that
 * the kernel can handle, and then we build all the user-level signal handling
 * stack-frames in one go after that.
 */
int do_signal(void *t, sigset_t *oldset, unsigned long *error, int *again_out)
{
        struct task_struct *task;
	siginfo_t info;
	struct k_sigaction *ka;
	int again;

	task = t;
	if(task == NULL) task = current;
	if (!oldset)
		oldset = &current->blocked;

	if(again_out) *again_out = 0;
	for (;;) {
		unsigned long signr;

		spin_lock_irq(&task->sigmask_lock);
		signr = dequeue_signal(&task->blocked, &info);
		spin_unlock_irq(&task->sigmask_lock);

		if (!signr)
			break;

		if ((task->flags & PF_PTRACED) && signr != SIGKILL) {
			/* Let the debugger run.  */
			task->exit_code = signr;
			task->state = TASK_STOPPED;
			notify_parent(task, SIGCHLD);
			schedule();

			/* We're back.  Did the debugger cancel the sig?  */
			if (!(signr = task->exit_code))
				continue;
			task->exit_code = 0;

			/* The debugger continued.  Ignore SIGSTOP.  */
			if (signr == SIGSTOP)
				continue;

			/* Update the siginfo structure.  Is this good?  */
			if (signr != info.si_signo) {
				info.si_signo = signr;
				info.si_errno = 0;
				info.si_code = SI_USER;
				info.si_pid = task->p_pptr->pid;
				info.si_uid = task->p_pptr->uid;
			}

			/* If the (new) signal is now blocked, requeue it.  */
			if (sigismember(&task->blocked, signr)) {
				send_sig_info(signr, &info, task);
				continue;
			}
		}

		ka = &task->sig->action[signr-1];
		if (ka->sa.sa_handler == SIG_IGN) {
			if (signr != SIGCHLD)
				continue;
			/* Check for SIGCHLD: it's special.  */
			while (sys_wait4(-1, NULL, WNOHANG, NULL) > 0)
				/* nothing */;
			continue;
		}

		if (ka->sa.sa_handler == SIG_DFL) {
			int exit_code = signr;

			/* Init gets no signals it doesn't want.  */
			if (task->pid == 1)
				continue;

			switch (signr) {
			case SIGCONT: case SIGCHLD: case SIGWINCH:
				continue;

			case SIGTSTP: case SIGTTIN: case SIGTTOU:
				if (is_orphaned_pgrp(task->pgrp))
					continue;
				/* FALLTHRU */

			case SIGSTOP:
				task->state = TASK_STOPPED;
				task->exit_code = signr;
				if (!(task->p_pptr->sig->action[SIGCHLD-1].sa.sa_flags & SA_NOCLDSTOP))
					notify_parent(task, SIGCHLD);
				schedule();
				continue;

			case SIGQUIT: case SIGILL: case SIGTRAP:
			case SIGABRT: case SIGFPE: case SIGSEGV:
			case SIGBUS: case SIGSYS: case SIGXCPU: case SIGXFSZ:
				lock_kernel();
				if (task->binfmt
				    && task->binfmt->core_dump
				    && task->binfmt->core_dump(signr, NULL, 
							       NULL))
					exit_code |= 0x80;
				unlock_kernel();
				/* FALLTHRU */

			default:
				lock_kernel();
				sigaddset(&task->signal, signr);
				recalc_sigpending(task);
				task->flags |= PF_SIGNALED;
				do_exit(exit_code);
				/* NOTREACHED */
			}
		}

		/* Whee!  Actually deliver the signal.  */
		again = handle_signal(task, signr, ka, oldset, error);
		if(again_out && (*again_out == 0)) *again_out = again;
		return(1);
	}
	return(0);
}

/*
 * Atomically swap in the new signal mask, and wait for a signal.
 */
int
sys_sigsuspend(int history0, int history1, old_sigset_t mask)
{
	sigset_t saveset;

	mask &= _BLOCKABLE;
	spin_lock_irq(&current->sigmask_lock);
	saveset = current->blocked;
	siginitset(&current->blocked, mask);
	recalc_sigpending(current);
	spin_unlock_irq(&current->sigmask_lock);

	while (1) {
		current->state = TASK_INTERRUPTIBLE;
		schedule();
		if (do_signal(current, &saveset, NULL, NULL))
			return -EINTR;
	}
}

int
sys_rt_sigsuspend(sigset_t *unewset, size_t sigsetsize)
{
	sigset_t saveset, newset;

	/* XXX: Don't preclude handling different sized sigset_t's.  */
	if (sigsetsize != sizeof(sigset_t))
		return -EINVAL;

	if (copy_from_user(&newset, unewset, sizeof(newset)))
		return -EFAULT;
	sigdelsetmask(&newset, ~_BLOCKABLE);

	spin_lock_irq(&current->sigmask_lock);
	saveset = current->blocked;
	current->blocked = newset;
	recalc_sigpending(current);
	spin_unlock_irq(&current->sigmask_lock);

	while (1) {
		current->state = TASK_INTERRUPTIBLE;
		schedule();
		if (do_signal(current, &saveset, NULL, NULL))
			return -EINTR;
	}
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
