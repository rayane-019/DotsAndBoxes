#ifndef GAME_H
#define GAME_H

/* Runs one full game. vs_bot = 0: two players, vs_bot = 1: player A vs bot (B).
 * Returns 0 when the game finished normally, -1 if input ended (EOF). */
int game_run(int vs_bot);

/* Runs one game over the network. fd is the connected socket,
 * me is 'A' (host, plays first) or 'B' (joined).
 * Returns 0 when the game finished, -1 if input ended or the other player left. */
int game_run_network(int fd, char me);

#endif
