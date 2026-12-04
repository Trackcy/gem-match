#ifndef INPUT_H
#define INPUT_H
#include "board.h"

typedef enum {
    IN_NONE = 0,
    IN_SELECT,   /* 点击了一个格子，a 有效 */
    IN_UNDO,
    IN_QUIT,
    IN_NEW
} InputType;

typedef struct {
    InputType type;
    Pos a;
} Input;

#endif
