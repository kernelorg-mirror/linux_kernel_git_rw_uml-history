LIB = ptproxy.a

OBJS = proxy.o ptrace.o sysdep.o wait.o

USER_CFLAGS = $(patsubst -I%,,$(CFLAGS))
USER_CFLAGS := $(patsubst -U$(SUBARCH),,$(USER_CFLAGS))
USER_CFLAGS += -I../include 

all: $(LIB)

$(LIB): $(OBJS) $(OX_OBJS)
	rm -f $@
	ar cr $@ $^

proxy.o: proxy.c
	gcc -D__KERNEL__ $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

ptrace.o: ptrace.c
	gcc -D__KERNEL__ $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

sysdep.o: sysdep.c
	gcc -D__KERNEL__ $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

wait.o: wait.c
	gcc -D__KERNEL__ $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

clean:
	rm -f *.o core child ptproxy

include $(TOPDIR)/Rules.make
