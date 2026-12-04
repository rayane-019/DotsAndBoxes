#ifndef OPPONENTS_H
#define OPPONENTS_H

#include "board.h"

void random_move(const Board *b, int *r1, int *c1, int *r2, int *c2);
void greedy_move(const Board *b, int *r1, int *c1, int *r2, int *c2);
void earlier_move(const Board *b, int *r1, int *c1, int *r2, int *c2);

#endif
