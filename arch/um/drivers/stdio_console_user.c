#include <stdio.h>
#include <unistd.h>
#include <signal.h>
#include <sched.h>
#include <errno.h>
#include <termios.h>
#include <fcntl.h>
#include <sys/select.h>
#include <sys/time.h>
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

  while((n = read(fd, &ch, sizeof(ch))) == sizeof(ch)){
    stdio_receive_char(fd, ch);
  }
  if((n < 0) && (errno != EAGAIN))
    printk("stdio_rcv_proc read failed, errno = %d\n", errno);
  enable_fd(fd);
}

void setup_fd(int fd)
{
  struct termios tt;
  unsigned long flags;

  flags = fcntl(fd, F_GETFL);
  flags |= O_NONBLOCK;
  flags &= ~O_ASYNC;
  if(fcntl(fd, F_SETFL, &flags) < 0){
    perror("fcntl setting flags");
    return;
  }  
  tcgetattr(fd, &tt);
  cfmakeraw(&tt);
  if(tcsetattr(fd, TCSADRAIN, &tt) < 0){
    printk("tcsetattr failed, errno = %d\n", errno);
    panic("stdio receive thread couldn't set fd raw");
  }
}

static void xterm_tramp(void *arg)
{
  unsigned long args;
  int n, tty, pid;
  char title[sizeof("Virtual Console nn\0")], flag[sizeof("Sxxnn\0")], c1, c2;

  args = (unsigned long) arg;
  c1 = args >> 24;
  c2 = (args >> 16) & 0xff;
  tty = (args >> 8) & 0xff;
  n = (args & 0xff);
  sprintf(flag, "-S%c%c%d", c1, c2, tty);
  sprintf(title, "Virtual Console %d", n);
  if((pid = fork()) != 0){
    register_pid(pid, 0);    
  }
  else {
    execlp("xterm", "xterm", flag, "-T", title, NULL);
  }
}

int open_vt(int n)
{
  int master, slave;
  char dev[] = "/dev/ptyXX", c;

  master = getmaster(dev);
  dev[strlen("/dev/")] = 't';
  slave = open(dev, O_RDWR);
  if(slave != -1){
    add_input_request(INPUT_CB, (void (*)(int)) xterm_tramp, 
		      (void *) ((dev[strlen("/dev/pty")] << 24) | 
				(dev[strlen("/dev/ptyX")] << 16) |
				(master << 8) | n));
    while((read(slave, &c, sizeof(c)) == sizeof(c)) && (c != '\n')) ;
  }
  setup_fd(slave);
  return(slave);
}
