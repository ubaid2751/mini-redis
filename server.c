#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>

const int32_t k_max_msg = 4096;

static int32_t read_full(int fd, char *buf, size_t n) {
    while (n > 0) {
        ssize_t rv = read(fd, buf, n);
        if (rv <= 0) {
            return -1;  // error, or unexpected EOF
        }
        assert((size_t)rv <= n);
        n -= (size_t)rv;
        buf += rv;
    }
    return 0;
}

static int32_t write_all(int fd, const char *buf, size_t n) {
    while (n > 0) {
        ssize_t rv = write(fd, buf, n);
        if (rv <= 0) {
            return -1;  // error
        }
        assert((size_t)rv <= n);
        n -= (size_t)rv;
        buf += rv;
    }
    return 0;
}

static int32_t one_request(int conn_fd) {
    char rbuf[4 + k_max_msg];
    int32_t errno = 0;
    int32_t err = read_full(conn_fd, rbuf, 4);

    if(err) {
        char* err_str = errno == 0 ? "EOF" : "read() error.";
        printf(err_str);
    }

    uint32_t len = 0;
    memcpy(&len, rbuf, 4);
    if (len > k_max_msg) {
        printf("too long");
        return -1;
    }

    err = read_full(conn_fd, &rbuf[4], len);
    if(err) {
        char* err_str = errno == 0 ? "EOF" : "read() error.";
        printf(err_str);
    }

    printf("client says: %.*s\n", len, &rbuf[4]);

    const char reply[] = "world";
    char wbuf[4 + sizeof(reply)];
    len = (uint32_t)sizeof(reply);
    memcpy(wbuf, &len, 4);
    memcpy(&wbuf[4], reply, len);

    return write_all(conn_fd, wbuf, len);
}

static int32_t query(int fd, const char* text) {
    uint32_t len = (uint32_t)strlen(text);
    if (len > k_max_msg) {
        return -1;
    }

    char wbuf[4 + k_max_msg];
    memcpy(wbuf, &len, 4);
    memcpy(&wbuf[4], text, len);
    int32_t err;
    if (err = write_all(fd, wbuf, 4 + len)) {
        return err;
    }

    char rbuf[4 + k_max_msg];
    int32_t errno = 0;
    int32_t err = read_full(fd, rbuf, 4);
    if (err) {
        char *errstr = errno == 0 ? "EOF" : "read() error";
        printf(errstr);
        return err;
    }
    memcpy(&len, rbuf, 4);  // assume little endian
    if (len > k_max_msg) {
        printf("too long");
        return -1;
    }
    // reply body
    err = read_full(fd, &rbuf[4], len);
    if (err) {
        printf("read() error");
        return err;
    }
    // do something
    printf("server says: %.*s\n", len, &rbuf[4]);
    return 0;
}

static void do_something(int conn_fd) {
    char rbuf[64] = {};
    ssize_t n = read(conn_fd, rbuf, sizeof(rbuf));

    if(n < 0) {
        printf("read() error.");
        return;
    }

    printf("client says: %s\n", rbuf);

    char wbuf[] = "world";
    write(conn_fd, wbuf, strlen(wbuf));
}

int main(int argc, char const *argv[]) {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if(server_fd < 0) {
        printf("Failed processing..");
    }

    int val = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &val, sizeof(val));

    struct sockaddr_in server_addr = {};
    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    server_addr.sin_port = htons(1234);

    printf("Port: %d\n", ntohs(server_addr.sin_port));

    if(bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        printf("Bind Failed");
    }

    if(listen(server_fd, SOMAXCONN) < 0) {
        printf("Listening Failed");
    }

    while(1) {
        struct sockaddr_in client_addr = {};
        socklen_t addrlen = sizeof(client_addr);

        int conn_fd = accept(server_fd, (struct sockaddr*)&client_addr, &addrlen);
        if(conn_fd < 0) {
            continue;
        }

        do_something(conn_fd);
        close(conn_fd);
    }

    return 0;
}
