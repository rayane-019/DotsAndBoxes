#include <stdlib.h>
#include <time.h>
#include "bot.h"

/* Strategy: minimax with alpha-beta pruning.
 * The bot looks several moves ahead (more as the board fills up, and to
 * the very end once 14 lines or fewer are left), assuming the opponent
 * always plays its best move, and picks the move with the best final
 * score difference (bot boxes - opponent boxes). */

#define MAX_LINES (DOT_ROWS * BOX_COLS + BOX_ROWS * DOT_COLS)   /* 25 + 24 = 49 */

/* One line of the board.
 * is_h = 1: horizontal line horiz[r][c], from dot (r,c) to dot (r,c+1)
 * is_h = 0: vertical line   vert[r][c],  from dot (r,c) to dot (r+1,c) */
typedef struct {
    int is_h, r, c;
} Line;

/* Number of drawn sides (0 to 4) of box (r,c). */
static int sides(const Board *b, int r, int c)
{
    return b->horiz[r][c] + b->horiz[r + 1][c] +
           b->vert[r][c] + b->vert[r][c + 1];
}

/* Writes the boxes touching line l into br[], bc[]. Returns how many (1 or 2). */
static int boxes_of_line(Line l, int br[2], int bc[2])
{
    int n = 0;

    if (l.is_h) {
        if (l.r > 0)        { br[n] = l.r - 1; bc[n] = l.c; n++; }   /* box above */
        if (l.r < BOX_ROWS) { br[n] = l.r;     bc[n] = l.c; n++; }   /* box below */
    } else {
        if (l.c > 0)        { br[n] = l.r; bc[n] = l.c - 1; n++; }   /* box left  */
        if (l.c < BOX_COLS) { br[n] = l.r; bc[n] = l.c;     n++; }   /* box right */
    }
    return n;
}

/* Converts a line into its two dots. */
static void line_to_dots(Line l, int *r1, int *c1, int *r2, int *c2)
{
    *r1 = l.r;
    *c1 = l.c;
    *r2 = l.is_h ? l.r : l.r + 1;
    *c2 = l.is_h ? l.c + 1 : l.c;
}

/* Fills lines[] with every line not drawn yet. Returns how many. */
static int free_lines(const Board *b, Line lines[])
{
    int r, c, n = 0;

    for (r = 0; r < DOT_ROWS; r++)
        for (c = 0; c < BOX_COLS; c++)
            if (!b->horiz[r][c]) {
                lines[n].is_h = 1; lines[n].r = r; lines[n].c = c; n++;
            }
    for (r = 0; r < BOX_ROWS; r++)
        for (c = 0; c < DOT_COLS; c++)
            if (!b->vert[r][c]) {
                lines[n].is_h = 0; lines[n].r = r; lines[n].c = c; n++;
            }
    return n;
}

/* 1 if some box touching l has exactly `count` sides already. */
static int touches_box_with(const Board *b, Line l, int count)
{
    int br[2], bc[2], i, n = boxes_of_line(l, br, bc);

    for (i = 0; i < n; i++)
        if (sides(b, br[i], bc[i]) == count)
            return 1;
    return 0;
}

/* The opponent of player p. */
static char other(char p)
{
    return p == 'A' ? 'B' : 'A';
}

/* Lets player p close every 3-sided box on b, again and again (chain
 * reaction), until none is left. Returns how many boxes p took. */
static int take_all_boxes(Board *b, char p)
{
    int taken = 0, found, r, c, r1, c1, r2, c2, done;
    Line side;

    do {
        found = 0;
        for (r = 0; r < BOX_ROWS; r++)
            for (c = 0; c < BOX_COLS; c++) {
                if (b->owner[r][c] != EMPTY || sides(b, r, c) != 3)
                    continue;
                /* Find the missing side of this box and draw it. */
                if (!b->horiz[r][c])          { side.is_h = 1; side.r = r;     side.c = c; }
                else if (!b->horiz[r + 1][c]) { side.is_h = 1; side.r = r + 1; side.c = c; }
                else if (!b->vert[r][c])      { side.is_h = 0; side.r = r;     side.c = c; }
                else                          { side.is_h = 0; side.r = r;     side.c = c + 1; }
                line_to_dots(side, &r1, &c1, &r2, &c2);
                done = board_play_move(b, r1, c1, r2, c2, p);
                if (done > 0) {
                    taken += done;
                    found = 1;
                }
            }
    } while (found);
    return taken;
}

/* ---------- Minimax with alpha-beta pruning ---------- */

#define BOT  'B'                     /* the bot is always player B */
#define INF  1000                    /* bigger than any score difference */

/* Score of a position for the bot: its boxes minus the opponent's. */
static int score(const Board *b)
{
    return board_count(b, BOT) - board_count(b, other(BOT));
}

/* Used when the search stops before the end of the game: the player to
 * move first takes every box it can (so we never stop in the middle of
 * a chain), then we score the board. */
static int evaluate(const Board *b, char to_move)
{
    Board copy = *b;

    take_all_boxes(&copy, to_move);
    return score(&copy);
}

/* Free lines sorted so the best ones are tried first (alpha-beta prunes
 * more that way): lines that close a box, then safe lines, then lines
 * that give a box its 3rd side. With shuffle = 1 the order inside each
 * group is random, so the bot does not always play the same game. */
static int ordered_moves(const Board *b, Line out[], int shuffle)
{
    Line all[MAX_LINES], tmp;
    int n = free_lines(b, all), k = 0, i, j, group;

    for (i = n - 1; shuffle && i > 0; i--) {   /* Fisher-Yates shuffle */
        j = rand() % (i + 1);
        tmp = all[i]; all[i] = all[j]; all[j] = tmp;
    }
    for (group = 0; group < 3; group++)
        for (i = 0; i < n; i++) {
            int closes = touches_box_with(b, all[i], 3);
            int gives  = touches_box_with(b, all[i], 2);
            if ((group == 0 && closes) ||
                (group == 1 && !closes && !gives) ||
                (group == 2 && !closes && gives))
                out[k++] = all[i];
        }
    return k;
}

/* Minimax: the bot (B) picks the move with the highest score, the
 * opponent (A) the move with the lowest. Closing a box gives the same
 * player another move, so `turn` only changes when no box is closed.
 * alpha = best score the bot is sure to get, beta = best score the
 * opponent is sure to get; once alpha >= beta the other moves cannot
 * change the result, so they are skipped (pruning). */
static int minimax(const Board *b, int depth, int alpha, int beta, char turn)
{
    Line moves[MAX_LINES];
    Board next;
    int n, i, v, best, done, r1, c1, r2, c2;

    if (board_is_full(b))
        return score(b);                 /* game over: exact score */
    if (depth == 0)
        return evaluate(b, turn);        /* search limit reached */

    n = ordered_moves(b, moves, 0);
    best = (turn == BOT) ? -INF : INF;
    for (i = 0; i < n; i++) {
        next = *b;                       /* try the move on a copy */
        line_to_dots(moves[i], &r1, &c1, &r2, &c2);
        done = board_play_move(&next, r1, c1, r2, c2, turn);
        v = minimax(&next, depth - 1, alpha, beta,
                    done > 0 ? turn : other(turn));
        if (turn == BOT) {               /* maximizing player */
            if (v > best) best = v;
            if (best > alpha) alpha = best;
        } else {                         /* minimizing player */
            if (v < best) best = v;
            if (best < beta) beta = best;
        }
        if (alpha >= beta)
            break;                       /* prune the remaining moves */
    }
    return best;
}

/* How many moves ahead to look. Fewer free lines = fewer choices per
 * move, so the bot can look further ahead in the same time. */
static int search_depth(int free_count)
{
    if (free_count > 40) return 2;
    if (free_count > 30) return 3;
    if (free_count > 24) return 4;
    if (free_count > 18) return 5;
    if (free_count > 14) return 7;
    return free_count;                   /* end of game: search to the end */
}

void bot_choose_move(const Board *b, int *r1, int *c1, int *r2, int *c2)
{
    static int seeded = 0;
    Line moves[MAX_LINES];
    Board next;
    int n, i, v, done, depth, best = 0, best_v = -INF, alpha = -INF;
    int a, bb, cc, d;

    if (!seeded) {                  /* so the bot does not always play the same game */
        srand((unsigned) time(NULL));
        seeded = 1;
    }

    n = ordered_moves(b, moves, 1);
    depth = search_depth(n);
    for (i = 0; i < n; i++) {
        next = *b;
        line_to_dots(moves[i], &a, &bb, &cc, &d);
        done = board_play_move(&next, a, bb, cc, d, BOT);
        v = minimax(&next, depth - 1, alpha, INF,
                    done > 0 ? BOT : other(BOT));
        if (v > best_v) {                /* strictly better: keep it */
            best_v = v;
            best = i;
        }
        if (best_v > alpha)
            alpha = best_v;
    }
    line_to_dots(moves[best], r1, c1, r2, c2);
}
