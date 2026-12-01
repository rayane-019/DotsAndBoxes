#ifndef NET_H
#define NET_H

#define NET_PORT 5000

/* Waits for the other player to connect on NET_PORT.
 * Prints this machine's IP addresses first. Returns the socket, or -1. */
int net_host(void);

/* Connects to the host at address ip. Returns the socket, or -1. */
int net_join(const char *ip);

/* Sends one move to the other player. Returns 0 on success, -1 on error. */
int net_send_move(int fd, int r1, int c1, int r2, int c2);

/* Starts the receiver thread, which reads the other player's moves
 * from the socket and puts them in a queue protected by a lock. */
int net_start(int fd);

/* Waits until the other player's next move is in the queue.
 * Returns 1 with the move, or -1 if the other player left. */
int net_wait_move(int *r1, int *c1, int *r2, int *c2);

/* Stops the receiver thread and closes the socket. */
void net_stop(int fd);

#endif
