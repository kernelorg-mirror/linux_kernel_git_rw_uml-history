OBJ = sys.o

OBJS = ptrace.o sigcontext.o checksum.o miscthings.o bitops.o

USER_CFLAGS = $(patsubst -I%,,$(CFLAGS))
USER_CFLAGS += -I../include -I$(TOPDIR)/include

all: $(OBJ)

$(OBJ): $(OBJS)
	rm -f $@
	$(LD) $(LINKFLAGS) --start-group $^ --end-group -o $@

ptrace.o: ptrace.c
	$(CC) -D__KERNEL__ $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

sigcontext.o: sigcontext.c
	$(CC) -D__KERNEL__ $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJS)

fastdep:

modules:

include $(TOPDIR)/Rules.make
