#ifndef __SYS_PTRACE_I386_H
#define __SYS_PTRACE_I386_H

struct sys_pt_regs {
  unsigned long regs[17];
};

#define EMPTY_REGS { { [ 0 ... 16 ] = 0 } }

#define UM_SYSCALL_RET(r) ((r)->regs[EAX])
#define UM_SP(r) ((r)->regs[UESP])
#define UM_SYSCALL_NR(r) ((r)->regs[ORIG_EAX])
#define UM_SYSCALL_ARG1(r) ((r)->regs[EBX])
#define UM_SYSCALL_ARG2(r) ((r)->regs[ECX])
#define UM_SYSCALL_ARG3(r) ((r)->regs[EDX])
#define UM_SYSCALL_ARG4(r) ((r)->regs[ESI])
#define UM_SYSCALL_ARG5(r) ((r)->regs[EDI])
#define UM_SYSCALL_ARG6(r) ((r)->regs[EBP])

#define UM_SYSCALL_NR_OFFSET (ORIG_EAX * sizeof(long))
#define UM_SP_OFFSET (UESP * sizeof(long))
#define UM_IP_OFFSET (EIP * sizeof(long))
#define UM_ELF_ZERO_OFFSET (EDX * sizeof(long))

#endif
