#ifndef __UM_ELF_H
#define __UM_ELF_H

#define ELF_HWCAP (0)

#define ELF_PLATFORM "i586"

#define SET_PERSONALITY(ex, ibcs2) do ; while(0)

#define ELF_ET_DYN_BASE (2 * TASK_SIZE / 3)

typedef int elf_gregset_t;
typedef int elf_fpregset_t;

#define ELF_EXEC_PAGESIZE 4096

#define elf_check_arch(x) (1)

#define ELF_CLASS ELFCLASS32
#define ELF_DATA        ELFDATA2LSB
#define ELF_ARCH        EM_386

#endif
