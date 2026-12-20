#include "shell.h"

Command menu_shortcut(WPARAM key, bool shift)
{
    switch (key) {
        case 'O': return shift ? QUICK_OPEN : OPEN_FILE;
        case 'N': return shift ? NEW_WINDOW : NEW_NOTE;
        case 'S': return shift ? SAVE_AS : SAVE_FILE;
        case 'T': return shift ? REOPEN_CLOSED : NONE;
        case 'W': return CLOSE_TAB;
        case 'Z': return UNDO;
        case 'Y': return REDO;
        case 'X': return CUT;
        case 'C': return COPY;
        case 'V': return PASTE;
        case 'A': return SELECT_ALL;
        case 'B': return BOLD;
        case 'I': return ITALIC;
        case 'U': return UNDERLINE;
        case 'H': return shift ? HIGHLIGHT : NONE;
        case 'M': return FORMULA_INLINE;
        case 'K': return LINK;
        case 'P': return PRINT_FILE;
        case 'F': return FIND;
        case 'D': return DELETE_SELECTION;
        case 'L': return LINE_ENDING;
        case '1': return HEADING_1;
        case '2': return HEADING_2;
        case '3': return HEADING_3;
        case '4': return HEADING_4;
        case '5': return HEADING_5;
        case '6': return HEADING_6;
        case '0': return PARAGRAPH;
        case ']': return INDENT;
        case '[': return OUTDENT;
        case ',': return PREFERENCES;
        case VK_OEM_2: return TOGGLE_SOURCE;
        case 'J': return STATUS_FOCUS;
        case VK_TAB: return NEXT_TAB;
        default: return NONE;
    }
}
