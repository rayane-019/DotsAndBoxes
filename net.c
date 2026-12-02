#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <ifaddrs.h>
#include "net.h"

/* ---------- connecting ---------- */

static void print_my_ips(void)
{
    struct ifaddrs *list, *it;
    char ip[INET_ADDRSTRLEN];

    if (getifaddrs(&list) != 0)
        return;
    printf("Your IP address (give it to the other player):\n");
    for (it = list; it != NULL; it = it->ifa_next) {
        if (it->ifa_addr == NULL || it->ifa_addr->sa_family != AF_INET)
            continue;
        inet_ntop(AF_INET, &((struct sockaddr_in *)it->ifa_addr)->sin_addr,
                  ip, sizeof ip);
        if (strcmp(ip, "127.0.0.1") != 0)
            printf("  %s\n", ip);
    }
    freeifaddrs(list);
}

int net_host(void)
{
    struct sockaddr_in addr;
    int server, fd, yes = 1;

    server = socket(AF_INET, SOCK_STREAM, 0);
    if (server < 0)
        return -1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);

    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);   /* any network card */
    addr.sin_port = htons(NET_PORT);

    if (bind(server, (struct sockaddr *)&addr, sizeof addr) < 0 ||
        listen(server, 1) < 0) {
        close(server);
        return -1;
    }
    print_my_ips();
    printf("Waiting for the other player on port %d...\n", NET_PORT);
    fflush(stdout);

    fd = accept(server, NULL, NULL);            /* blocks until they connect */
    close(server);                              /* only one player needed */
    return fd;
}

int net_join(const char *ip)
{
    struct sockaddr_in addr;
    int fd = socket(AF_INET, SOCK_STREAM, 0);

    if (fd < 0)
        return -1;
    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_port = htons(NET_PORT);
    if (inet_pton(AF_INET, ip, &addr.sin_addr) != 1 ||
        connect(fd, (struct sockaddr *)&addr, sizeof addr) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

int net_send_move(int fd, int r1, int c1, int r2, int c2)
{
    char msg[32];
    int len = snprintf(msg, sizeof msg, "%d %d %d %d\n", r1, c1, r2, c2);

    /* MSG_NOSIGNAL: if the other player is gone, send() returns -1
     * instead of the kernel killing our game with SIGPIPE. */
    return send(fd, msg, len, MSG_NOSIGNAL) == len ? 0 : -1;
}

/* ---------- receiver thread + queue protected by a lock ---------- */

#define QUEUE_SIZE 64

static int queue[QUEUE_SIZE][4];
static int q_head, q_count;                  /* first move, number of moves */
static int peer_left;                        /* 1 when the other player is gone */
static pthread_mutex_t q_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t q_ready = PTHREAD_COND_INITIALIZER;
static pthread_t receiver;

/* Runs in its own thread: reads lines like "1 2 1 3" from the socket. */
static void *receive_loop(void *arg)
{
    int fd = *(int *)arg;
    char buf[256], line[64];
    int len = 0, n, i, m[4];

    for (;;) {
        n = recv(fd, buf, sizeof buf, 0);
        if (n <= 0)
            break;                               /* closed or error */
        for (i = 0; i < n; i++) {
            if (buf[i] != '\n') {
                if (len < (int)sizeof line - 1)
                    line[len++] = buf[i];
                continue;
            }
            line[len] = '\0';
            len = 0;
            if (sscanf(line, "%d %d %d %d", &m[0], &m[1], &m[2], &m[3]) != 4)
                continue;
            pthread_mutex_lock(&q_lock);         /* only one thread at a time */
            if (q_count < QUEUE_SIZE) {
                memcpy(queue[(q_head + q_count) % QUEUE_SIZE], m, sizeof m);
                q_count++;
            }
            pthread_cond_signal(&q_ready);       /* wake up the game */
            pthread_mutex_unlock(&q_lock);
        }
    }
    pthread_mutex_lock(&q_lock);
    peer_left = 1;
    pthread_cond_signal(&q_ready);
    pthread_mutex_unlock(&q_lock);
    return NULL;
}

static int socket_fd;

int net_start(int fd)
{
    q_head = q_count = peer_left = 0;
    socket_fd = fd;
    return pthread_create(&receiver, NULL, receive_loop, &socket_fd) == 0 ? 0 : -1;
}

int net_wait_move(int *r1, int *c1, int *r2, int *c2)
{
    int ok = -1;

    pthread_mutex_lock(&q_lock);
    while (q_count == 0 && !peer_left)
        pthread_cond_wait(&q_ready, &q_lock);    /* sleeps, releases the lock */
    if (q_count > 0) {
        *r1 = queue[q_head][0]; *c1 = queue[q_head][1];
        *r2 = queue[q_head][2]; *c2 = queue[q_head][3];
        q_head = (q_head + 1) % QUEUE_SIZE;
        q_count--;
        ok = 1;
    }
    pthread_mutex_unlock(&q_lock);
    return ok;
}

void net_stop(int fd)
{
    shutdown(fd, SHUT_RDWR);                     /* makes recv() return 0 */
    pthread_join(receiver, NULL);                /* wait for the thread to end */
    close(fd);
}
