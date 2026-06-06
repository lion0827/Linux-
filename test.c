#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

#define DEVICE_PATH "/dev/mychardev"
#define BUF_SIZE 128

int main()
{
    int fd;
    char write_buf[] = "Hello, kernel driver!";
    char read_buf[BUF_SIZE] = {0};
    ssize_t ret;

    // 打开设备
    fd = open(DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        perror("Failed to open device");
        return 1;
    }
    printf("Device opened successfully\n");

    // 写入字符串
    ret = write(fd, write_buf, strlen(write_buf));
    if (ret < 0) {
        perror("Failed to write");
        close(fd);
        return 1;
    }
    printf("Wrote %ld bytes: %s\n", ret, write_buf);

    // 读取字符串
    ret = read(fd, read_buf, BUF_SIZE);
    if (ret < 0) {
        perror("Failed to read");
        close(fd);
        return 1;
    }
    printf("Read %ld bytes: %s\n", ret, read_buf);

    // 关闭设备
    close(fd);
    return 0;