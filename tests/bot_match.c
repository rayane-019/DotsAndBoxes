/* Plays many games between our minimax bot (B) and another player (A)
 * without the display, and prints the results.
 *
 *   ./tests/bot_match <games> random|greedy|earlier
 *
 * Every move from both sides goes through board_play_move(), so an
 * invalid move is caught. A and B take turns starting the game. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "board.h"
#include "bot.h"
#include "opponents.h"

typedef void (*MoveFn)(const Board *, int *, int *, int *, int *);

int main(int argc, char *argv[])
{
    MoveFn opponent;
    int games, g, wins = 0, losses = 0, draws = 0, bot_moves = 0, invalid = 0;
    long bot_boxes = 0;
    double slowest = 0, total_time = 0;

    if (argc != 3 || (games = atoi(argv[1])) <= 0) {
        printf("usage: %s <games> random|greedy|earlier\n", argv[0]);
        return 1;
    }
    if (strcmp(argv[2], "random") == 0)       opponent = random_move;
    else if (strcmp(argv[2], "greedy") == 0)  opponent = greedy_move;
    else if (strcmp(argv[2], "earlier") == 0) opponent = earlier_move;
    else {
        printf("unknown opponent: %s\n", argv[2]);
        return 1;
    }
    srand((unsigned) time(NULL));

    for (g = 0; g < games; g++) {
        Board b;
        char p = (g % 2 == 0) ? 'A' : 'B';   /* who starts */
        int r1, c1, r2, c2, res, a, sb;

        board_init(&b);
        while (!board_is_full(&b)) {
            if (p == 'B') {
                clock_t t = clock();
                double s;
                bot_choose_move(&b, &r1, &c1, &r2, &c2);
                s = (double) (clock() - t) / CLOCKS_PER_SEC;
                total_time += s;
                if (s > slowest)
                    slowest = s;
                bot_moves++;
            } else {
                opponent(&b, &r1, &c1, &r2, &c2);
            }
            res = board_play_move(&b, r1, c1, r2, c2, p);
            if (res < 0) {
                printf("invalid move by %c in game %d: %d %d %d %d\n",
                       p, g + 1, r1, c1, r2, c2);
                invalid++;
                break;
            }
            if (res == 0)
                p = (p == 'A') ? 'B' : 'A';
        }
        sb = board_count(&b, 'B');
        a = board_count(&b, 'A');
        bot_boxes += sb;
        if (sb > a)      wins++;
        else if (sb < a) losses++;
        else             draws++;
    }

    printf("minimax vs %-8s %5d games: %5d W %4d L %4d D | "
           "avg %.1f boxes | %d moves, avg %.4f s, slowest %.3f s | "
           "%d invalid\n",
           argv[2], games, wins, losses, draws,
           (double) bot_boxes / games, bot_moves,
           total_time / bot_moves, slowest, invalid);
    return invalid != 0;
}
