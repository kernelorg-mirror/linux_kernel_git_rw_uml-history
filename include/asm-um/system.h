#ifndef __UM_SYSTEM_H
#define __UM_SYSTEM_H

#include "asm/arch/system.h"

#undef prepare_to_switch
#undef switch_to
#undef __save_flags
#undef __restore_flags
#undef __cli
#undef __sti
#undef cli
#undef sti
#undef local_irq_save
#undef local_irq_restore
#undef local_irq_disable
#undef local_irq_enable

#define prepare_to_switch() do ; while(0)

void switch_to(void *prev, void *next, void *last);

extern int save_sigmask(void);
extern void restore_sigmask(int n);
extern void block_signals(void);
extern void unblock_signals(void);

#define local_irq_save(flags) do { (flags) = save_sigmask(); } while(0)

#define local_irq_restore(flags) do { restore_sigmask(flags); } while(0)

#define local_irq_enable() unblock_signals()
#define local_irq_disable() block_signals()

#define __sti() unblock_signals()
#define sti() unblock_signals()
#define __cli() block_signals()
#define cli() block_signals()

#define __save_flags(x) local_irq_save(x)
#define save_flags(x) __save_flags(x)

#define __restore_flags(x) local_irq_restore(x)
#define restore_flags(x) __restore_flags(x)

#endif
