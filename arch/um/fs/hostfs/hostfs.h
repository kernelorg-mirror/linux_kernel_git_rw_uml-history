#ifndef __UM_FS_HOSTFS
#define __UM_FS_HOSTFS

enum hostfs_file_type { HOSTFS_FILE, HOSTFS_DIR };

extern int stat_file(char *path, int *dev_out, int *mode_out, int *nlink_out,
		     int *uid_out, int *gid_out, unsigned long *size_out, 
		     unsigned long *atime_out, unsigned long *mtime_out, 
		     unsigned long *ctime_out, int *blksize_out, 
		     int *blocks_out);
extern int access_file(char *path, int r, int w, int x);
extern int open_file(char *path, int r, int w);
extern enum hostfs_file_type file_type(const char *path);
extern void *open_dir(char *path, int *err_out);
extern char *read_dir(void *stream, unsigned long *pos, int *len_out);
extern void close_file(void *stream);
extern void close_dir(void *stream);
extern int read_file(int fd, unsigned long long *offset, char *buf, int len);
extern int lseek_file(int fd, unsigned long long offset, int whence);
extern int file_create(char *name, int ur, int uw, int ux, int gr, 
		       int gw, int gx, int or, int ow, int ox);

#endif
