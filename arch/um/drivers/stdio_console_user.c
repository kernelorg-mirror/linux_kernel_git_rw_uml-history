#include <stdio.h>
#include <unistd.h>
#include <signal.h>
#include <sched.h>
#include <errno.h>
#include <termios.h>
#include <fcntl.h>
#include <sys/select.h>
#include "stdio_console.h"
#include "user_util.h"
#include "kern_util.h"
#include "user.h"

void stdio_write(int fd, const char *string, int len)
{
  static int need_cr = 0;
  int i;

  for(i=0;i<len;i++){
    if(*string == '\n') need_cr = 1;
    else if(need_cr){
      if(*string != '\r') write(fd, "\r", 1);
      need_cr = 0;
    }
    write(fd, string++, 1);
  }
}

void stdio_rcv_proc(int fd)
{
  int n;
  char ch;

  if((n = read(fd, &ch, sizeof(ch))) < 0){
    if(errno != EAGAIN)
      printk("stdio_rcv_proc read failed, errno = %d\n", errno);
    return;
  }
  stdio_receive_char(fd, ch);
}

void setup_fd(int fd)
{
  struct termios tt;
  unsigned long flags;

  if(fcntl(fd, F_GETFL, &flags) < 0){
    perror("fcntl getting flags");
    return;
  }
  printk("fd %d has flags 0x%x\n", flags);
  flags |= O_NONBLOCK;
  if(fcntl(fd, F_SETFL, &flags) < 0){
    perror("fcntl setting flags");
    return;
  }  
  printk("fd %d now has flags 0x%x\n", flags);
  tcgetattr(fd, &tt);
  cfmakeraw(&tt);
  if(tcsetattr(fd, TCSADRAIN, &tt) < 0){
    printk("tcsetattr failed, errno = %d\n", errno);
    panic("stdio receive thread couldn't set fd raw");
  }
}

static int about_to_exec = 0;

static int xterm_tramp(void *arg)
{
  char **args;

  args = arg;
  about_to_exec = 1;
  execlp("xterm", "xterm", args[0], "-T", args[1], NULL);
  return(-1);
}

int open_vt(int n)
{
  unsigned long stack;
  int master, slave, pid;
  char title[sizeof("Virtual Console nn\0")], dev[] = "/dev/ptyXX";
  char flag[sizeof("Sxxnn\0")], *args[2], c;

  master = getmaster(dev);
  dev[strlen("/dev/")] = 't';
  slave = open(dev, O_RDWR);
  if(slave != -1){
    sprintf(title, "Virtual Console %d", n);
    sprintf(flag, "-S%c%c%d", dev[strlen("/dev/pty")], 
	    dev[strlen("/dev/ptyX")], master);
    stack = alloc_stack();
    args[0] = &flag[0];
    args[1] = &title[0];
    pid = clone(xterm_tramp, (void *) stack_sp(stack), SIGCHLD, args);
    register_pid(pid, 0);
    while((read(slave, &c, sizeof(c)) == sizeof(c)) && (c != '\n')) ;
    if(!about_to_exec) panic("Freeing stack too soon in open_vt");
    about_to_exec = 0;
    free_stack(stack);
  }
  setup_fd(slave);
  return(slave);
}
