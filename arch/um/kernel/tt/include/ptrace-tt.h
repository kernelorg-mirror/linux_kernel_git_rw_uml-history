/* 
 * Copyright (C) 2000, 2001, 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __PTRACE_TT_H
#define __PTRACE_TT_H

#ifdef CONFIG_MODE_TT
#include "sysdep/sc.h"
#else

#define SC_IP(regs) (0)
#define SC_SP(regs) (0)
#define SC_EFLAGS(regs) (0)
#define SC_EAX(regs) (0)
#define SC_EBX(regs) (0)
#define SC_ECX(regs) (0)
#define SC_EDX(regs) (0)
#define SC_ESI(regs) (0)
#define SC_EDI(regs) (0)
#define SC_EBP(regs) (0)
#define SC_CS(regs) (0)
#define SC_SS(regs) (0)
#define SC_DS(regs) (0)
#define SC_ES(regs) (0)
#define SC_FS(regs) (0)
#define SC_GS(regs) (0)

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
