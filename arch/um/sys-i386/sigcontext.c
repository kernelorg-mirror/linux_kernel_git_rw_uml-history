#include <asm/ptrace.h>
#include <asm/sigcontext.h>
#include "sysdep/ptrace.h"
#include "user_util.h"

void fill_in_sigcontext(void *sc_ptr, struct sys_pt_regs *regs,
			unsigned long cr2, int err)
{
  struct sigcontext *sc;

  sc = sc_ptr;
  sc->ebx = regs->regs[EBX];
  sc->ecx = regs->regs[ECX];
  sc->edx = regs->regs[EDX];
  sc->esi = regs->regs[ESI];
  sc->edi = regs->regs[EDI];
  sc->ebp = regs->regs[EBP];
  sc->eax = regs->regs[EAX];
  sc->ds = regs->regs[DS];
  sc->es = regs->regs[ES];
  sc->fs = regs->regs[FS];
  sc->gs = regs->regs[GS];
  sc->eip = regs->regs[EIP];
  sc->cs = regs->regs[CS];
  sc->eflags = regs->regs[EFL];
  sc->esp_at_signal = regs->regs[UESP];
  sc->ss = regs->regs[SS];
  sc->err = err;
  sc->cr2 = cr2;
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
