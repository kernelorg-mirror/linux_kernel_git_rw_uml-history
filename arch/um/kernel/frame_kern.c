/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "asm/ptrace.h"
#include "asm/uaccess.h"
#include "asm/signal.h"
#include "frame_kern.h"
#include "sigcontext.h"
#include "sysdep/ptrace.h"
#include "choose-mode.h"
#include "mode.h"

int copy_siginfo_to_user(siginfo_t *to, siginfo_t *from)
{
	if (!access_ok (VERIFY_WRITE, to, sizeof(siginfo_t)))
		return -EFAULT;
	if (from->si_code < 0)
		return __copy_to_user(to, from, sizeof(siginfo_t));
	else {
		int err;

		/* If you change siginfo_t structure, please be sure
		   this code is fixed accordingly.
		   It should never copy any pad contained in the structure
		   to avoid security leaks, but must copy the generic
		   3 ints plus the relevant union member.  */
		err = __put_user(from->si_signo, &to->si_signo);
		err |= __put_user(from->si_errno, &to->si_errno);
		err |= __put_user((short)from->si_code, &to->si_code);
		/* First 32bits of unions are always present.  */
		err |= __put_user(from->si_pid, &to->si_pid);
		switch (from->si_code >> 16) {
		case __SI_FAULT >> 16:
			break;
		case __SI_CHLD >> 16:
			err |= __put_user(from->si_utime, &to->si_utime);
			err |= __put_user(from->si_stime, &to->si_stime);
			err |= __put_user(from->si_status, &to->si_status);
		default:
			err |= __put_user(from->si_uid, &to->si_uid);
			break;
		}
		return err;
	}
}

static int copy_restorer(void (*restorer)(void), unsigned long start, 
			 unsigned long sr_index, int sr_relative)
{
	unsigned long sr;

	if(sr_relative){
		sr = (unsigned long) restorer;
		sr += start + sr_index;
		restorer = (void (*)(void)) sr;
	}

	return(copy_to_user((void *) (start + sr_index), &restorer, 
			    sizeof(restorer)));
}

static int copy_sc_to_user(void *to, struct pt_regs *from)
{
	return(CHOOSE_MODE(copy_sc_to_user_tt(to, from->regs.mode.tt, 
					      &signal_frame_sc_sr.arch),
			   copy_sc_to_user_skas(to, &from->regs,
						current->thread.extern_pid)));
}

int setup_signal_stack_si(unsigned long stack_top, int sig, 
			  unsigned long handler, void (*restorer)(void), 
			  struct pt_regs *regs, siginfo_t *info, 
			  sigset_t *mask)
{
	unsigned long start, sc, sigs, sr;
	void *sip;
	int sig_size = _NSIG_WORDS * sizeof(unsigned long);

	start = stack_top - signal_frame_si.common.len - 
		sc_size(&signal_frame_sc.arch) - sig_size;
	sip = (void *) (start + signal_frame_si.si_index);
	sc = start + signal_frame_si.common.len;
	sigs = sc + sc_size(&signal_frame_sc.arch);

	if(restorer == NULL){
		sr = (unsigned long) signal_frame_si.common.data;
		sr += signal_frame_si.common.sr_index;
		restorer = *((void (**)(void)) sr);
	}

	if(copy_sc_to_user((void *) sc, regs) ||
	   copy_to_user((void *) start, signal_frame_si.common.data,
			signal_frame_si.common.len) ||
	   copy_to_user((void *) (start + signal_frame_si.common.sig_index), 
			&sig, sizeof(sig)) ||
	   copy_siginfo_to_user(sip, info) ||
	   copy_to_user((void *) (start + signal_frame_si.sip_index), &sip,
			sizeof(sip)) ||
	   copy_to_user((void *) sigs, mask, sig_size) ||
	   copy_restorer(restorer, start, signal_frame_si.common.sr_index,
			 signal_frame_si.common.sr_relative))
		return(1);
	
	PT_REGS_IP(regs) = handler;
	PT_REGS_SP(regs) = start + signal_frame_sc.common.sp_index;
	return(0);
}

int setup_signal_stack_sc(unsigned long stack_top, int sig, 
			  unsigned long handler, void (*restorer)(void), 
			  struct pt_regs *regs, sigset_t *mask)
{
	int sig_size = (_NSIG_WORDS - 1) * sizeof(unsigned long);
	unsigned long sigs, sr;
	unsigned long start = stack_top - signal_frame_sc_sr.common.len - 
		sig_size;
	void *user_sc = (void *) (start + signal_frame_sc_sr.sc_index);

	if(restorer == NULL){
		sr = (unsigned long) signal_frame_sc_sr.common.data;
		sr += signal_frame_sc_sr.common.sr_index;
		restorer = *((void (**)(void)) sr);
	}

	sigs = start + signal_frame_sc_sr.common.len;
	if(copy_to_user((void *) start, signal_frame_sc_sr.common.data, 
			signal_frame_sc_sr.common.len) ||
	   copy_to_user((void *) (start + signal_frame_sc_sr.common.sig_index),
			&sig, sizeof(sig)) ||
	   copy_sc_to_user(user_sc, regs) ||
	   copy_to_user(sc_sigmask(user_sc), mask, sizeof(mask->sig[0])) ||
	   copy_to_user((void *) sigs, &mask->sig[1], sig_size) ||
	   copy_restorer(restorer, start, signal_frame_sc_sr.common.sr_index,
			 signal_frame_sc_sr.common.sr_relative))
		return(1);

	PT_REGS_IP(regs) = handler;
	PT_REGS_SP(regs) = start + signal_frame_sc_sr.common.sp_index;

	return(0);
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
