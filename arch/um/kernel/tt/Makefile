# 
# Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
# Licensed under the GPL
#

O_TARGET = tt.o

obj-y = exec_kern.o process_kern.o syscall_user.o tracer.o

USER_OBJS = $(filter %_user.o,$(obj-y)) tracer.o

include $(TOPDIR)/Rules.make

$(USER_OBJS) : %.o: %.c
	$(CC) $(CFLAGS_$@) $(USER_CFLAGS) -c -o $@ $<

clean :
