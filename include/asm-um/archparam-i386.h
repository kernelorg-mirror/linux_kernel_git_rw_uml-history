#ifndef __UM_ARCHPARAM_I386_H
#define __UM_ARCHPARAM_I386_H

/********* Bits for asm-um/elf.h ************/

#include "user.h"

#define ELF_PLATFORM "i586"

#define ELF_ET_DYN_BASE (2 * TASK_SIZE / 3)

typedef unsigned long elf_greg_t;

#define ELF_NGREG (sizeof (struct user_regs_struct) / sizeof(elf_greg_t))
typedef elf_greg_t elf_gregset_t[ELF_NGREG];

typedef int elf_fpregset_t;

#define ELF_DATA        ELFDATA2LSB
#define ELF_ARCH        EM_386

#define ELF_PLAT_INIT(r) do { \
	((struct sys_pt_regs *) regs)->regs[EBX] = 0; \
	((struct sys_pt_regs *) regs)->regs[ECX] = 0; \
	((struct sys_pt_regs *) regs)->regs[EDX] = 0; \
	((struct sys_pt_regs *) regs)->regs[ESI] = 0; \
	((struct sys_pt_regs *) regs)->regs[EDI] = 0; \
	((struct sys_pt_regs *) regs)->regs[EBP] = 0; \
	((struct sys_pt_regs *) regs)->regs[EAX] = 0; \
} while(0);

/* Shamelessly stolen from include/asm-i386/elf.h */

#define ELF_CORE_COPY_REGS(pr_reg, regs)			\
	pr_reg[0] = ((struct sys_pt_regs *) regs)->regs[EBX];		\
	pr_reg[1] = ((struct sys_pt_regs *) regs)->regs[ECX];		\
	pr_reg[2] = ((struct sys_pt_regs *) regs)->regs[EDX];		\
	pr_reg[3] = ((struct sys_pt_regs *) regs)->regs[ESI];		\
	pr_reg[4] = ((struct sys_pt_regs *) regs)->regs[EDI];		\
	pr_reg[5] = ((struct sys_pt_regs *) regs)->regs[EBP];		\
	pr_reg[6] = ((struct sys_pt_regs *) regs)->regs[EAX];		\
	pr_reg[7] = ((struct sys_pt_regs *) regs)->regs[DS];		\
	pr_reg[8] = ((struct sys_pt_regs *) regs)->regs[ES];		\
	/* fake once used fs and gs selectors? */			\
	pr_reg[9] = ((struct sys_pt_regs *) regs)->regs[DS];		\
	pr_reg[10] = ((struct sys_pt_regs *) regs)->regs[DS];		\
	pr_reg[11] = ((struct sys_pt_regs *) regs)->regs[ORIG_EAX];	\
	pr_reg[12] = ((struct sys_pt_regs *) regs)->regs[EIP];		\
	pr_reg[13] = ((struct sys_pt_regs *) regs)->regs[CS];		\
	pr_reg[14] = ((struct sys_pt_regs *) regs)->regs[EFL];		\
	pr_reg[15] = ((struct sys_pt_regs *) regs)->regs[UESP];		\
	pr_reg[16] = ((struct sys_pt_regs *) regs)->regs[SS];

/********* Bits for asm-um/delay.h **********/

typedef unsigned long um_udelay_t;

/********* Nothing for asm-um/hardirq.h **********/

/********* Nothing for asm-um/hw_irq.h **********/

/********* Nothing for asm-um/string.h **********/

#endif
