#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netdb.h>
#include <unistd.h>

const char *HTTP_HEADER = "HTTP/1.1 %d %s\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: %d\r\nConnection: close\r\n\r\n%s";

int parse_host_port(char *addr, char *ip, int *port, size_t ip_size);

int parse_host_port(char *addr, char *ip, int *port, size_t ip_size) {
    char *delim = strchr(addr, ':');
    if (delim == NULL || delim == addr) {
        return 1;
    }

    int iplen = delim-addr;
    if (iplen >= (int)ip_size) {
        return 1;
    }
    strncpy(ip, addr, iplen);
    ip[iplen] = '\0';
    *port = atoi(delim + 1);

    return 0;
}

int main() {
    int returncode = 1;
    static int debug = 0;
    if (getenv("DEBUG")) debug = 1;

    char addr[256] = "127.0.0.1:8080";
    const char *env_addr = getenv("ADDR");

    if (env_addr == NULL) {
        printf("[INFO] ADDR not set, continueing with %s\n", addr);
    } else {
        snprintf(addr, sizeof(addr), "%s", env_addr);
    }

    char ip[32*8];
    int port;
    if (parse_host_port(addr, ip, &port, sizeof(ip)) != 0) {
        fprintf(stderr, "[ERR] Invalid address: %s\n", addr);
        return 1;
    }
    if (debug) printf("addr: %s, ip: %s, port: %d\n", addr, ip, port);

    struct addrinfo ai = {
        .ai_socktype = SOCK_STREAM, // tcp
        .ai_family   = AF_UNSPEC,
        .ai_flags    = AI_PASSIVE,
    };
    struct addrinfo *res = NULL;
    char p[6];
    snprintf(p, sizeof(p), "%d", port);
    int ret = getaddrinfo(ip, p, &ai, &res);
    if (ret != 0) {
        printf("getaddrinfo: %s", gai_strerror(ret));
        return 1;
    }

    int sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock < 0) {
        perror("socket");
        goto exit;
    }

    if (bind(sock, res->ai_addr, res->ai_addrlen) != 0) {
        perror("bind");
        goto exit;
    }

    if (listen(sock, SOMAXCONN) != 0) {
        perror("listen");
        goto exit;
    }

    for (;;) {
        struct sockaddr_storage client = {0};
        socklen_t len = sizeof client;
        int conn = accept(sock, (struct sockaddr *)&client, &len);
        if (conn < 0) { perror("accept");
            continue;
        }
        char clienthost[NI_MAXHOST];
        char clientport[NI_MAXSERV];
        int ret = getnameinfo((struct sockaddr *)&client, sizeof client, clienthost, sizeof clienthost, clientport, sizeof clientport, NI_NUMERICHOST | NI_NUMERICSERV);
        if (ret != 0) {
            fprintf(stderr, "getnameinfo: %s\n", gai_strerror(ret));
            close(conn);
            continue;
        }

        printf("connected: %s:%s\n", clienthost, clientport);

        size_t req_size = 1024 * 1024; // 1MB
        unsigned char *req_buf = malloc(req_size);
        if (req_buf == NULL) {
            perror("malloc");
            close(conn);
            continue;
        }
        req_buf[0] = '\0';
        size_t size_written = 0;

        while (!strstr((char *)req_buf, "\r\n\r\n")) {
            ssize_t retread = read(conn, req_buf + size_written, req_size - size_written - 1);
            if (retread < 0) {
                perror("read");
                break;
            } else if (retread == 0) {
                break;
            } else {
                size_written += retread;
            }
            req_buf[size_written] = '\0';
        }

        if (debug) printf("%s", req_buf);
        free(req_buf);

        char response[16384];
        char body[8192] = "Hello World over HTTP\n";
        int written = snprintf(response, sizeof response, HTTP_HEADER, 200, "OK", (int)strlen(body), body);
        write(conn, response, written);
        close(conn);
    }

exit:
    if (sock > 0) close(sock);
    freeaddrinfo(res);
    return returncode;
}
