# 
# Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
# Licensed under the GPL
#

O_TARGET = um.o

obj-y = config.o exec_kern.o exec_user.o exitcode.o frame_kern.o frame.o \
	helper.o init_task.o irq.o irq_user.o ksyms.o mem.o mem_user.o \
	process.o process_kern.o ptrace.o reboot.o resource.o sigio_user.o \
	sigio_kern.o signal_kern.o signal_user.o smp.o syscall_kern.o \
	syscall_user.o sysrq.o sys_call_table.o tempfile.o time.o \
	time_kern.o tlb.o trap_kern.o trap_user.o uaccess_user.o um_arch.o \
	umid.o user_syms.o user_util.o

ifeq ($(CONFIG_BLK_DEV_INITRD), y)
  obj-y += initrd_kern.o initrd_user.o
endif

subdir-$(CONFIG_MODE_TT) += tt
subdir-$(CONFIG_MODE_SKAS) += skas

obj-y += $(join $(subdir-y),$(subdir-y:%=/%.o))

# user_syms.o not included here because Rules.make has its own ideas about
# building anything in export-objs

USER_OBJS = $(filter %_user.o,$(obj-y)) config.o helper.o process.o \
	tempfile.o time.o tty_log.o umid.o user_util.o 

export-objs = ksyms.o process_kern.o signal_kern.o user_syms.o

UNMAP_CFLAGS := $(patsubst -pg -DPROFILING,,$(USER_CFLAGS))
UNMAP_CFLAGS := $(patsubst -fprofile-arcs -ftest-coverage,,$(UNMAP_CFLAGS))

ifeq ($(CONFIG_MODULES), y)
  DMODULES = -D__CONFIG_MODULES__
endif

ifeq ($(CONFIG_MODVERSIONS), y)
  DMODVERSIONS = -D__CONFIG_MODVERSIONS__
endif

ifeq ($(CONFIG_GPROF), y)
    obj-y += gprof_syms.o
    export-objs += gprof_syms.o
endif

ifeq ($(CONFIG_GCOV), y)
    obj-y += gmon_syms.o
    export-objs += gmon_syms.o
endif

ifeq ($(CONFIG_TTY_LOG), y)
    obj-y += tty_log.o
    USER_OBJS += tty_log.o
endif

CFLAGS_user_syms.o = -D__AUTOCONF_INCLUDED__ $(DMODULES) $(DMODVERSIONS) \
	-I/usr/include -I../include

CFLAGS_frame.o := $(patsubst -fomit-frame-pointer,,$(USER_CFLAGS))

include $(TOPDIR)/Rules.make

$(O_TARGET) : unmap_fin.o

$(USER_OBJS) : %.o: %.c
	$(CC) $(CFLAGS_$@) $(USER_CFLAGS) -c -o $@ $<

unmap.o: unmap.c
	$(CC) $(UNMAP_CFLAGS) -c -o $@ $<

unmap_fin.o : unmap.o
	ld -r -o $@ $< -lc -L/usr/lib

# This has to be separate because it needs be compiled with frame pointers
# regardless of how the rest of the kernel is built.

frame.o: frame.c
	$(CC) $(CFLAGS_$@) -c -o $@ $<

QUOTE = 'my $$config=`cat $(TOPDIR)/.config`; $$config =~ s/"/\\"/g ; while(<STDIN>) { $$_ =~ s/CONFIG/$$config/; print $$_ }'

config.c : config.c.in $(TOPDIR)/.config
	$(PERL) -e $(QUOTE) < config.c.in > $@

clean:
	$(RM) config.c

modules:

fastdep:

dep:

archmrproper: clean
