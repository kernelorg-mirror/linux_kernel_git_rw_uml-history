/* 
 * Copyright (C) 2000, 2001, 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __SYSDEP_I386_PTRACE_H
#define __SYSDEP_I386_PTRACE_H

#include "uml-config.h"
#include "ptrace-tt.h"
#include "ptrace-skas.h"

struct uml_pt_regs {
	unsigned long args[6];
	long syscall;
	int is_user;
	union {
#ifdef CONFIG_MODE_TT
		void *tt;
#endif
#ifdef CONFIG_MODE_SKAS
		unsigned long skas[FRAME_SIZE];
#endif
	} mode;
};

#define EMPTY_UML_PT_REGS { \
	syscall : 	-1, \
	args : 		{ [0 ... 5] = 0 }, \
	is_user :	0 }

extern int mode_tt;

#define UPT_IP(regs) (mode_tt ? SC_IP((regs)->mode.tt) : \
			        REGS_IP((regs)->mode.skas))
#define UPT_SP(regs) (mode_tt ? SC_SP((regs)->mode.tt) : \
			        REGS_SP((regs)->mode.skas))
#define UPT_EFLAGS(regs) (mode_tt ? SC_EFLAGS((regs)->mode.tt) : \
			        REGS_EFLAGS((regs)->mode.skas))
#define UPT_EAX(regs) (mode_tt ? SC_EAX((regs)->mode.tt) : \
			        REGS_EAX((regs)->mode.skas))
#define UPT_EBX(regs) (mode_tt ? SC_EBX((regs)->mode.tt) : \
			        REGS_EBX((regs)->mode.skas))
#define UPT_ECX(regs) (mode_tt ? SC_ECX((regs)->mode.tt) : \
			        REGS_ECX((regs)->mode.skas))
#define UPT_EDX(regs) (mode_tt ? SC_EDX((regs)->mode.tt) : \
			        REGS_EDX((regs)->mode.skas))
#define UPT_ESI(regs) (mode_tt ? SC_ESI((regs)->mode.tt) : \
			        REGS_ESI((regs)->mode.skas))
#define UPT_EDI(regs) (mode_tt ? SC_EDI((regs)->mode.tt) : \
			        REGS_EDI((regs)->mode.skas))
#define UPT_EBP(regs) (mode_tt ? SC_EBP((regs)->mode.tt) : \
			        REGS_EBP((regs)->mode.skas))
#define UPT_ORIG_EAX(regs) ((regs)->syscall)
#define UPT_CS(regs) (mode_tt ? SC_CS((regs)->mode.tt) : \
			        REGS_CS((regs)->mode.skas))
#define UPT_SS(regs) (mode_tt ? SC_SS((regs)->mode.tt) : \
			        REGS_SS((regs)->mode.skas))
#define UPT_DS(regs) (mode_tt ? SC_DS((regs)->mode.tt) : \
			        REGS_DS((regs)->mode.skas))
#define UPT_ES(regs) (mode_tt ? SC_ES((regs)->mode.tt) : \
			        REGS_ES((regs)->mode.skas))
#define UPT_FS(regs) (mode_tt ? SC_FS((regs)->mode.tt) : \
			        REGS_FS((regs)->mode.skas))
#define UPT_GS(regs) (mode_tt ? SC_GS((regs)->mode.tt) : \
			        REGS_GS((regs)->mode.skas))
#define UPT_SC(regs) ((regs)->mode.tt)

#define UPT_REG(regs, reg) \
	({	unsigned long val; \
		switch(reg){ \
		case EIP: val = UPT_IP(regs); break; \
		case UESP: val = UPT_SP(regs); break; \
		case EAX: val = UPT_EAX(regs); break; \
		case EBX: val = UPT_EBX(regs); break; \
		case ECX: val = UPT_ECX(regs); break; \
		case EDX: val = UPT_EDX(regs); break; \
		case ESI: val = UPT_ESI(regs); break; \
		case EDI: val = UPT_EDI(regs); break; \
		case EBP: val = UPT_EBP(regs); break; \
		case ORIG_EAX: val = UPT_ORIG_EAX(regs); break; \
		case CS: val = UPT_CS(regs); break; \
		case SS: val = UPT_SS(regs); break; \
		case DS: val = UPT_DS(regs); break; \
		case ES: val = UPT_ES(regs); break; \
		case FS: val = UPT_FS(regs); break; \
		case GS: val = UPT_GS(regs); break; \
		case EFL: val = UPT_EFLAGS(regs); break; \
		default :  \
			panic("Bad register in UPT_REG : %d\n", reg);  \
			val = -1; \
		} \
	        val; \
	})
	

#define UPT_SET(regs, reg, val) \
	do { \
		switch(reg){ \
		case EIP: UPT_IP(regs) = val; break; \
		case UESP: UPT_SP(regs) = val; break; \
		case EAX: UPT_EAX(regs) = val; break; \
		case EBX: UPT_EBX(regs) = val; break; \
		case ECX: UPT_ECX(regs) = val; break; \
		case EDX: UPT_EDX(regs) = val; break; \
		case ESI: UPT_ESI(regs) = val; break; \
		case EDI: UPT_EDI(regs) = val; break; \
		case EBP: UPT_EBP(regs) = val; break; \
		case ORIG_EAX: UPT_ORIG_EAX(regs) = val; break; \
		case CS: UPT_CS(regs) = val; break; \
		case SS: UPT_SS(regs) = val; break; \
		case DS: UPT_DS(regs) = val; break; \
		case ES: UPT_ES(regs) = val; break; \
		case FS: UPT_FS(regs) = val; break; \
		case GS: UPT_GS(regs) = val; break; \
		case EFL: UPT_EFLAGS(regs) = val; break; \
		default :  \
			panic("Bad register in UPT_SET : %d\n", reg);  \
			break; \
		} \
	} while (0)

#define UPT_SET_SYSCALL_RETURN(regs, res) \
	SC_SET_SYSCALL_RETURN((regs)->mode.tt, (res))

#define UPT_RESTART_SYSCALL(regs) SC_RESTART_SYSCALL((regs)->mode.tt)
#define UPT_ORIG_SYSCALL(regs) UPT_EAX(regs)
#define UPT_SYSCALL_NR(regs) ((regs)->syscall)
#define UPT_SYSCALL_RET(regs) UPT_EAX(regs)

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
