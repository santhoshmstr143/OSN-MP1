#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fcntl.h"

int main(int argc, char *argv[])
{
    int fd = open("README", O_RDONLY);
    if (fd < 0)
    {
        printf("Unable to open file\n");
        exit(1);
    }
    char buf[100];
    uint before = getreadcount();
    printf("Bytes read so far: %d\n", before);
    read(fd, buf, 100);
    close(fd);
    uint after = getreadcount();
    printf("Bytes read after reading: %d\n", after);
    printf("Increase: %d\n", after - before);
    exit(0);
}
