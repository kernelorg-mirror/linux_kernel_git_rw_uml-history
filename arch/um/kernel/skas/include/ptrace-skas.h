/* 
 * Copyright (C) 2000, 2001, 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __PTRACE_SKAS_H
#define __PTRACE_SKAS_H

#include "uml-config.h"

#ifdef CONFIG_MODE_SKAS

#error Need to write a bunch of macros

#else

extern unsigned long dummy_reg;

#define REGS_IP(regs) (dummy_reg)
#define REGS_SP(regs) (dummy_reg)
#define REGS_EFLAGS(regs) (dummy_reg)
#define REGS_EAX(regs) (dummy_reg)
#define REGS_EBX(regs) (dummy_reg)
#define REGS_ECX(regs) (dummy_reg)
#define REGS_EDX(regs) (dummy_reg)
#define REGS_ESI(regs) (dummy_reg)
#define REGS_EDI(regs) (dummy_reg)
#define REGS_EBP(regs) (dummy_reg)
#define REGS_CS(regs) (dummy_reg)
#define REGS_SS(regs) (dummy_reg)
#define REGS_DS(regs) (dummy_reg)
#define REGS_ES(regs) (dummy_reg)
#define REGS_FS(regs) (dummy_reg)
#define REGS_GS(regs) (dummy_reg)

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
