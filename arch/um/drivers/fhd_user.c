#include <unistd.h>
#include <sys/stat.h>
#include <sys/fcntl.h>

extern void panic(char *fmt, ...);

int open_fhd_fs(char *file)
{
  return(open(file, O_RDWR, 0));
}

int lseek_fhd_fs(int fd, int offset)
{
  return(lseek(fd, offset, SEEK_SET));
}

int read_fhd_fs(int fd, char *buffer, int len)
{
  return(read(fd, buffer, len));
}

int write_fhd_fs(int fd, char *buffer, int len)
{
  return(write(fd, buffer, len));
}
