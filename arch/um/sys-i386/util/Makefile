all : mk_sc mk_thread

mk_sc : mk_sc.o
	$(CC) -o mk_sc mk_sc.o

mk_sc.o : mk_sc.c
	$(CC) -c $< 

mk_thread : mk_thread_user.o mk_thread_kern.o
	$(CC) -o mk_thread mk_thread_user.o mk_thread_kern.o

mk_thread_user.o : mk_thread_user.c
	$(CC) -c $< 

mk_thread_kern.o : mk_thread_kern.c
	$(CC) $(CFLAGS) -c $< 

clean :
	$(RM) mk_sc mk_thread

archmrproper : clean

fastdep :

include $(TOPDIR)/Rules.make
