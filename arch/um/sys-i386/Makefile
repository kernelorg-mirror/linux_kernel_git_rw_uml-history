OBJ = sys.o

OBJS = checksum.o old-checksum.o ptrace.o semaphore.o sigcontext.o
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

checksum.S: $(TOPDIR)/arch/$(SUBARCH)/lib/checksum.S
	ln -s $< $@

old-checksum.c: $(TOPDIR)/arch/$(SUBARCH)/lib/old-checksum.c
	ln -s $< $@

semaphore.c: $(TOPDIR)/arch/$(SUBARCH)/kernel/semaphore.c
	ln -s $< $@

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
