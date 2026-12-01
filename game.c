#include <stdio.h>
#include "game.h"
#include "board.h"
#include "display.h"
#include "bot.h"
#include "net.h"

#define LINE_LEN 128

/* Reads one line and parses 4 integers into r1 c1 r2 c2.
 * Returns 1 on success, 0 on bad format, -1 on EOF. */
static int read_move(int *r1, int *c1, int *r2, int *c2)
{
    char line[LINE_LEN];
    char extra;

    if (fgets(line, sizeof line, stdin) == NULL)
        return -1;
    if (sscanf(line, "%d %d %d %d %c", r1, c1, r2, c2, &extra) != 4)
        return 0;
    return 1;
}

static void explain_error(int code)
{
    switch (code) {
    case MOVE_OUT_OF_RANGE:
        printf("Invalid move: rows must be 0-%d and columns 0-%d.\n",
               DOT_ROWS - 1, DOT_COLS - 1);
        break;
    case MOVE_NOT_ADJACENT:
        printf("Invalid move: the two dots must be next to each other "
               "(horizontally or vertically).\n");
        break;
    case MOVE_ALREADY_TAKEN:
        printf("Invalid move: that line is already drawn.\n");
        break;
    default:
        printf("Invalid move.\n");
    }
}

int game_run(int vs_bot)
{
    Board board;
    char player = 'A';
    int r1, c1, r2, c2, status, result;
    int bot_turn;

    board_init(&board);
    display_separator();
    display_board(&board);

    while (!board_is_full(&board)) {
        bot_turn = vs_bot && player == 'B';

        if (bot_turn) {
            bot_choose_move(&board, &r1, &c1, &r2, &c2);
            printf("Bot (B) plays: %d %d %d %d\n", r1, c1, r2, c2);
        } else {
            printf("Player %c's turn. Enter the row and column of the first dot "
                   "(e.g., A0 -> 0 0) and second dot: ", player);
            fflush(stdout);

            status = read_move(&r1, &c1, &r2, &c2);
            if (status == -1)
                return -1;
            if (status == 0) {
                printf("Please enter 4 numbers, e.g. 0 0 0 1\n");
                continue;
            }
        }

        result = board_play_move(&board, r1, c1, r2, c2, player);
        if (result < 0) {
            if (bot_turn) {             /* should never happen: bot bug */
                printf("Error: the bot chose an invalid move.\n");
                return 0;
            }
            explain_error(result);
            continue;
        }

        display_scores(&board);
        display_board(&board);

        /* Completing a box gives the same player another turn. */
        if (result == 0)
            player = (player == 'A') ? 'B' : 'A';
    }

    display_winner(&board);
    return 0;
}

int game_run_network(int fd, char me)
{
    Board board;
    char player = 'A';
    int r1, c1, r2, c2, status, result, eof = 0;

    if (net_start(fd) != 0) {
        printf("Could not start the network thread.\n");
        return -1;
    }
    printf("Connected! You are player %c.\n", me);
    board_init(&board);
    display_separator();
    display_board(&board);

    while (!board_is_full(&board)) {
        if (player == me) {
            printf("Your turn (%c). Enter the row and column of the first dot "
                   "(e.g., A0 -> 0 0) and second dot: ", me);
            fflush(stdout);
            status = read_move(&r1, &c1, &r2, &c2);
            if (status == -1) {
                eof = 1;
                break;
            }
            if (status == 0) {
                printf("Please enter 4 numbers, e.g. 0 0 0 1\n");
                continue;
            }
            result = board_play_move(&board, r1, c1, r2, c2, player);
            if (result < 0) {
                explain_error(result);
                continue;
            }
            if (net_send_move(fd, r1, c1, r2, c2) != 0) {
                printf("Lost the connection.\n");
                break;
            }
        } else {
            printf("Waiting for player %c...\n", player);
            fflush(stdout);
            if (net_wait_move(&r1, &c1, &r2, &c2) == -1) {
                printf("The other player left the game.\n");
                break;
            }
            printf("Player %c plays: %d %d %d %d\n", player, r1, c1, r2, c2);
            result = board_play_move(&board, r1, c1, r2, c2, player);
            if (result < 0) {
                printf("Error: received an invalid move.\n");
                break;
            }
        }

        display_scores(&board);
        display_board(&board);
        if (result == 0)
            player = (player == 'A') ? 'B' : 'A';
    }

    net_stop(fd);
    if (eof)
        return -1;
    if (board_is_full(&board))
        display_winner(&board);
    return 0;
}
