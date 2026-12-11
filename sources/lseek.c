#include <mint/osbind.h>
#include <unistd.h>


off_t lseek(__ptos_fd_t fd, off_t offset, int whence)
{
	return Fseek(offset, fd, whence);
}
