/* 
 * Copyright (C) 2000, 2001, 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __PTRACE_SKAS_H
#define __PTRACE_SKAS_H

#include "uml-config.h"

#ifdef CONFIG_MODE_SKAS

#include "skas_ptregs.h"

#define UPT_FRAME_SIZE 17

#define REGS_IP(regs) ((regs)[0])
#define REGS_SP(regs) ((regs)[0])
#define REGS_EFLAGS(regs) ((regs)[0])
#define REGS_EAX(regs) ((regs)[0])
#define REGS_EBX(regs) ((regs)[0])
#define REGS_ECX(regs) ((regs)[0])
#define REGS_EDX(regs) ((regs)[0])
#define REGS_ESI(regs) ((regs)[0])
#define REGS_EDI(regs) ((regs)[0])
#define REGS_EBP(regs) ((regs)[0])
#define REGS_CS(regs) ((regs)[0])
#define REGS_SS(regs) ((regs)[0])
#define REGS_DS(regs) ((regs)[0])
#define REGS_ES(regs) ((regs)[0])
#define REGS_FS(regs) ((regs)[0])
#define REGS_GS(regs) ((regs)[0])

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
