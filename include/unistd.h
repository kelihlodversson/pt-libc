#include <stdlib.h>
#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

int isatty (__ptos_fd_t handle);
char *ttyname(__ptos_fd_t handle);
int ttyname_r(__ptos_fd_t handle, char *buffer, size_t size);
ssize_t read (__ptos_fd_t __fd, void *__buf, size_t __nbytes);
ssize_t write (__ptos_fd_t __fd, __const void *__buf, size_t __n);
__ptos_fd_t open(const char *filename, int access, ...);
int close(__ptos_fd_t fd);
int unlink(const char *filename);
off_t lseek(__ptos_fd_t fd, off_t offset, int whence);
void _exit (int __status) __attribute__ ((__noreturn__));
int chdir(const char *filename);
int execve(const char *path, char *const argv[], char *const envp[]);
unsigned int sleep (unsigned int __seconds);
char* getcwd(char* buffer, size_t bufflen);
int rmdir(const char *);
int symlink(const char *, const char *);
ssize_t readlink(const char *, char *, size_t);

#ifdef __cplusplus
}
#endif
