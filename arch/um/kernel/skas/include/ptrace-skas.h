/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __PTRACE_SKAS_H
#define __PTRACE_SKAS_H

#include "uml-config.h"

#ifdef CONFIG_MODE_SKAS

#include "skas_ptregs.h"

#define HOST_FRAME_SIZE 17

#define REGS_IP(regs) ((regs)[HOST_IP])
#define REGS_SP(regs) ((regs)[HOST_SP])
#define REGS_EFLAGS(regs) ((regs)[HOST_EFLAGS])
#define REGS_EAX(regs) ((regs)[HOST_EAX])
#define REGS_EBX(regs) ((regs)[HOST_EBX])
#define REGS_ECX(regs) ((regs)[HOST_ECX])
#define REGS_EDX(regs) ((regs)[HOST_EDX])
#define REGS_ESI(regs) ((regs)[HOST_ESI])
#define REGS_EDI(regs) ((regs)[HOST_EDI])
#define REGS_EBP(regs) ((regs)[HOST_EBP])
#define REGS_CS(regs) ((regs)[HOST_CS])
#define REGS_SS(regs) ((regs)[HOST_SS])
#define REGS_DS(regs) ((regs)[HOST_DS])
#define REGS_ES(regs) ((regs)[HOST_ES])
#define REGS_FS(regs) ((regs)[HOST_FS])
#define REGS_GS(regs) ((regs)[HOST_GS])

#define REGS_SET_SYSCALL_RETURN(regs, res) REGS_EAX(regs) = (res)

#endif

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
