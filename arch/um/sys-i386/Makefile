OBJ = sys.o

OBJS = checksum.o ldt.o old-checksum.o ptrace.o ptrace_user.o semaphore.o \
	sigcontext.o
OX_OBJS = ksyms.o

USER_CFLAGS = $(patsubst -I%,,$(CFLAGS))
USER_CFLAGS += -I../include

CFLAGS += -I../include

SYMLINKS = semaphore.c old-checksum.c checksum.S

all: $(OBJ)

$(OBJ): $(OBJS) $(OX_OBJS)
	rm -f $@
	$(LD) $(LINKFLAGS) --start-group $^ --end-group -o $@

sigcontext.o: sigcontext.c
	$(CC) -D__KERNEL__ $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

ldt.o: ldt.c
	$(CC) -D__KERNEL__ $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

ptrace_user.o: ptrace_user.c
	$(CC) -D__KERNEL__ $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

checksum.S old-checksum.c: 
	-rm -f $@
	-ln -s $(TOPDIR)/arch/i386/lib/$@ $@

semaphore.c:
	-rm -f $@
	-ln -s $(TOPDIR)/arch/i386/kernel/$@ $@

clean:
	rm -f $(OBJS) $(OX_OBJS)

fastdep:

archmrproper:
	rm -f $(SYMLINKS)

archclean:
	rm -f link.ld
	@$(MAKEBOOT) clean

archdep:
	@$(MAKEBOOT) dep

modules:

include $(TOPDIR)/Rules.make
