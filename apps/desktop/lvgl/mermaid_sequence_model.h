#ifndef AETHER_VERSE_MERMAID_SEQUENCE_MODEL_H
#define AETHER_VERSE_MERMAID_SEQUENCE_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#define SQ_SOURCE 8192
#define SQ_LABEL 192
#define SQ_PEOPLE 12
#define SQ_ROWS 96
#define SQ_MESSAGES 64
#define SQ_DEPTH 8
#define SQ_PAD 16
#define SQ_SELF 30
 typedef enum {
    SOLID, DASH, ARROW, DASH_ARROW, OPEN, DASH_OPEN, CROSS, DASH_CROSS,
    LEFT_NOTE, RIGHT_NOTE, OVER_NOTE, LOOP, ALT, OPT, PAR, BRANCH, END, ON, OFF
} SeqKind;

typedef struct { const char *id, *label; int x, width; bool actor; } SeqPerson;
typedef struct { const char *label; int first, last, opacity; uint32_t color; } SeqBox;
typedef struct { int x, y, bottom; } SeqBar;
typedef struct {
    SeqKind kind;
    const char *label;
    int a, b, sign, number, depth, close;
    int x, y, w, h, from, to;
} SeqRow;
typedef struct {
    SeqPerson people[SQ_PEOPLE];
    SeqBox boxes[SQ_PEOPLE];
    SeqRow rows[SQ_ROWS];
    SeqBar bars[SQ_ROWS];
    int np, nb, nr, nm, na, numbering, max_depth;
    int top, head, left, right, bottom;
} Sequence;

bool verse_sequence_parse(Sequence *sequence, char *source);

#endif
