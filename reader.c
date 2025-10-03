#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <stdlib.h>

#define DRIVER_NAME "/dev/shubham"
#define POP_DATA _IOR('a', 'c', struct data)

struct data {
    int length;
    char data[0];
};

int main(void) {
    int fd = open(DRIVER_NAME, O_RDWR);
    if (fd < 0) {
        perror("Failed to open device");
        return -1;
    }

    struct data *d = malloc(sizeof(struct data) + 3);
    d->length = 3;

    int ret = ioctl(fd, POP_DATA, d);
    if (ret < 0) {
        perror("POP_DATA failed");
    } else {
        printf("Popped data: %.*s\n", d->length, d->data);
    }

    close(fd);
    free(d);
    return ret;
}
