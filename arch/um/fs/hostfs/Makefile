EXTRA_CFLAGS += -I../../include
USER_CFLAGS = $(patsubst -I%,,$(CFLAGS))

O_TARGET := hostfs.o
O_OBJS   := hostfs_kern.o hostfs_user.o
M_OBJS   := $(O_TARGET)

hostfs_user.o : hostfs_user.c
	gcc -D__KERNEL__ $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

include $(TOPDIR)/Rules.make
