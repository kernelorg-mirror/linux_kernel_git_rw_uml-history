/* 
 * Copyright (C) 2000, 2001, 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <stddef.h>
#include <asm/ptrace.h>
#include <asm/sigcontext.h>
#include "sysdep/ptrace.h"
#include "kern_util.h"
#include "frame.h"

int copy_sigcontext_to_user(void *sc_ptr, struct sys_pt_regs *regs,
			     unsigned long cr2, int error)
{
	struct sigcontext *sc;
	int err;

	sc = sc_ptr;
	err = 0;
	err |= copy_to_user_proc(&sc->ebx, &regs->regs[EBX], sizeof(sc->ebx));
	err |= copy_to_user_proc(&sc->ecx, &regs->regs[ECX], sizeof(sc->ecx));
	err |= copy_to_user_proc(&sc->edx, &regs->regs[EDX], sizeof(sc->edx));
	err |= copy_to_user_proc(&sc->esi, &regs->regs[ESI], sizeof(sc->esi));
	err |= copy_to_user_proc(&sc->edi, &regs->regs[EDI], sizeof(sc->edi));
	err |= copy_to_user_proc(&sc->ebp, &regs->regs[EBP], sizeof(sc->ebp));
	err |= copy_to_user_proc(&sc->eax, &regs->regs[EAX], sizeof(sc->eax));
	err |= copy_to_user_proc(&sc->ds, &regs->regs[DS], sizeof(sc->ds));
	err |= copy_to_user_proc(&sc->es, &regs->regs[ES], sizeof(sc->es));
	err |= copy_to_user_proc(&sc->fs, &regs->regs[FS], sizeof(sc->fs));
	err |= copy_to_user_proc(&sc->gs, &regs->regs[GS], sizeof(sc->gs));
	err |= copy_to_user_proc(&sc->eip, &regs->regs[EIP], sizeof(sc->eip));
	err |= copy_to_user_proc(&sc->cs, &regs->regs[CS], sizeof(sc->cs));
	err |= copy_to_user_proc(&sc->eflags, &regs->regs[EFL], 
				 sizeof(sc->eflags));
	err |= copy_to_user_proc(&sc->esp_at_signal, &regs->regs[UESP], 
				 sizeof(sc->esp_at_signal));
	err |= copy_to_user_proc(&sc->ss, &regs->regs[SS], sizeof(sc->ss));
	err |= copy_to_user_proc(&sc->err, &error, sizeof(sc->err));
	err |= copy_to_user_proc(&sc->cr2, &cr2, sizeof(sc->cr2));
	return(err);
}

void fill_in_regs(struct sys_pt_regs *regs, void *sc_ptr)
{
	struct sigcontext *sc;

	sc = sc_ptr;
	regs->regs[EBX] = sc->ebx;
	regs->regs[ECX] = sc->ecx;
	regs->regs[EDX] = sc->edx;
	regs->regs[ESI] = sc->esi;
	regs->regs[EDI] = sc->edi;
	regs->regs[EBP] = sc->ebp;
	regs->regs[EAX] = sc->eax;
	regs->regs[DS] = sc->ds;
	regs->regs[ES] = sc->es;
	regs->regs[FS] = sc->fs;
	regs->regs[GS] = sc->gs;
	regs->regs[EIP] = sc->eip;
	regs->regs[CS] = sc->cs;
	regs->regs[EFL] = sc->eflags;
	regs->regs[UESP] = sc->esp_at_signal;
	regs->regs[SS] = sc->ss;
}

int copy_sc_to_user(void *to_ptr, void *from_ptr, void *data)
{
	struct arch_frame_data *arch = data;
	struct sigcontext *to = to_ptr, *from = from_ptr;
	struct _fpstate *to_fp, *from_fp;
	int err;

	to_fp = (struct _fpstate *)((unsigned long) to + sizeof(*to));
	from_fp = from->fpstate;
	err = copy_to_user_proc(to, from, sizeof(*to));
	if(from_fp != NULL){
		err |= copy_to_user_proc(&to->fpstate, &to_fp,
					 sizeof(to->fpstate));
		err |= copy_to_user_proc(to_fp, from_fp, arch->fpstate_size);
	}
	return(err);
}

int copy_sc_from_user(void *to_ptr, void *from_ptr)
{
	struct sigcontext *to = to_ptr, *from = from_ptr;
	struct _fpstate *to_fp, *from_fp;
	int err;

	to_fp = to->fpstate;
	from_fp = from->fpstate;
	err = copy_from_user_proc(to, from, sizeof(*to));
	if(to_fp != NULL)
		err |= copy_from_user_proc(to_fp, from_fp, sizeof(*to_fp));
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
