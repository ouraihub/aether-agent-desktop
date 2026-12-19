#ifndef VERSE_MENU_CATALOG_H
#define VERSE_MENU_CATALOG_H

#include "shell.h"

#define ITEM_COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define ITEMS(a) (a), ITEM_COUNT(a)

typedef enum MenuCategory {
    FILE_MENU, EDIT_MENU, PARAGRAPH_MENU, FORMAT_MENU, VIEW_MENU, THEME_MENU,
    HELP_MENU
} MenuCategory;

typedef struct MenuItem {
    Command action;
    const char *name;
    const char *key;
} MenuItem;

static const MenuItem file_items[] = {
    {NEW_NOTE, "新建", "Ctrl+N"}, {NEW_WINDOW, "新建窗口", "Ctrl+Shift+N"},
    {MEETING, "从模板新建…", NULL}, {0},
    {OPEN_FILE, "打开…", "Ctrl+O"}, {OPEN_DIR, "打开文件夹…", NULL},
    {QUICK_OPEN, "快速打开…", "Ctrl+Shift+O"},
    {RECENT_MENU, "打开最近文件", "›"},
    {REOPEN_CLOSED, "重新打开关闭的文件", "Ctrl+Shift+T"}, {0},
    {SAVE_FILE, "保存", "Ctrl+S"}, {SAVE_AS, "另存为…", "Ctrl+Shift+S"},
    {SAVE_ALL, "保存全部", NULL}, {0},
    {RENAME_FILE, "重命名…", NULL},
    {REVEAL_FILE, "在文件资源管理器中显示", NULL},
    {COPY_PATH, "复制文件路径", NULL}, {FILE_PROPERTIES, "文档属性…", NULL},
    {VERSION_HISTORY, "版本历史…", NULL},
    {REOPEN_ENCODING, "选择编码重新打开", "仅 UTF-8"}, {0},
    {IMPORT_FILE, "导入…", NULL}, {EXPORT_FILE, "导出", "›"},
    {PRINT_FILE, "打印…", "Ctrl+Alt+P"}, {0},
    {CLOSE_TAB, "关闭标签页", "Ctrl+W"}, {0},
    {PREFERENCES, "偏好设置…", "Ctrl+,"}, {0}, {QUIT, "退出", "Alt+F4"}
};
static const MenuItem edit_items[] = {
    {UNDO, "撤销", "Ctrl+Z"}, {REDO, "重做", "Ctrl+Shift+Z"}, {0},
    {CUT, "剪切", "Ctrl+X"}, {COPY, "复制", "Ctrl+C"},
    {PASTE, "粘贴", "Ctrl+V"}, {COPY_AS, "复制 / 粘贴为…", "›"},
    {SELECT_ALL, "全选", "Ctrl+A"}, {0},
    {SELECT_MENU, "选择", "›"}, {DELETE_SELECTION, "删除", "›"},
    {MOVE_UP, "上移行 / 段落", NULL},
    {MOVE_DOWN, "下移行 / 段落", NULL},
    {UNAVAILABLE, "跳转到", "›"}, {0},
    {FIND, "查找", "Ctrl+F"}, {UNAVAILABLE, "图像工具", "›"},
    {LINE_ENDING, "换行符", "›"},
    {UNAVAILABLE, "中英文之间自动加空格", NULL}, {0},
    {UNAVAILABLE, "键入时检查拼写", NULL},
    {UNAVAILABLE, "表情与符号", NULL}
};
static const MenuItem paragraph_items[] = {
    {HEADING_1, "一级标题", "Ctrl+1"},
    {HEADING_2, "二级标题", "Ctrl+2"},
    {HEADING_3, "三级标题", "Ctrl+3"},
    {HEADING_4, "四级标题", "Ctrl+4"},
    {HEADING_5, "五级标题", "Ctrl+5"},
    {HEADING_6, "六级标题", "Ctrl+6"}, {0},
    {PARAGRAPH, "段落", "Ctrl+0"}, {0},
    {PROMOTE_HEADING, "提升标题级别", "Ctrl+="},
    {DEMOTE_HEADING, "降低标题级别", "Ctrl+-"}, {0},
    {INSERT_TABLE, "插入表格…", "Ctrl+Alt+T"}, {TABLE_MENU, "表格", "›"},
    {CODE_BLOCK, "代码块", "Ctrl+Alt+C"},
    {FORMULA_BLOCK, "公式块", "Ctrl+Alt+B"},
    {MERMAID_BLOCK, "图表 (Mermaid)", NULL}, {0},
    {QUOTE, "引用", "Ctrl+Alt+Q"}, {TASK_LIST, "提示块", "›"}, {0},
    {NUMBERED, "有序列表", "Ctrl+Alt+O"},
    {BULLET, "无序列表", "Ctrl+Alt+U"},
    {TASK_LIST, "任务列表", "Ctrl+Alt+X"},
    {TOGGLE_TASK, "切换任务状态", NULL}, {0},
    {INDENT, "增加缩进", "Ctrl+]"}, {OUTDENT, "减少缩进", "Ctrl+["}, {0},
    {INSERT_ABOVE, "在上方插入段落", NULL},
    {INSERT_BELOW, "在下方插入段落", NULL}, {0},
    {FOOTNOTE, "脚注", NULL},
    {HORIZONTAL_RULE, "水平分割线", "Ctrl+Alt+-"}
};
static const MenuItem table_items[] = {
    {TABLE_ROW_ABOVE, "上方插入行", NULL},
    {TABLE_ROW_BELOW, "下方插入行", NULL},
    {TABLE_COLUMN_BEFORE, "左侧插入列", NULL},
    {TABLE_COLUMN_AFTER, "右侧插入列", NULL}, {0},
    {TABLE_COLUMN_LEFT, "左移该列", NULL},
    {TABLE_COLUMN_RIGHT, "右移该列", NULL},
    {TABLE_TRANSPOSE, "行列转置", NULL}, {0},
    {TABLE_ALIGN_LEFT, "列左对齐", NULL},
    {TABLE_ALIGN_CENTER, "列居中对齐", NULL},
    {TABLE_ALIGN_RIGHT, "列右对齐", NULL}, {0},
    {TABLE_DELETE_ROW, "删除行", NULL},
    {TABLE_DELETE_COLUMN, "删除列", NULL},
    {TABLE_DELETE, "删除表格", NULL}, {0},
    {TABLE_SELECT_CELL, "选择当前单元格", NULL}
};
static const MenuItem format_items[] = {
    {BOLD, "加粗", "Ctrl+B"}, {ITALIC, "斜体", "Ctrl+I"},
    {UNDERLINE, "下划线", "Ctrl+U"}, {INLINE_CODE, "代码", "Ctrl+`"},
    {STRIKE, "删除线", "Ctrl+Shift+`"}, {0},
    {HIGHLIGHT, "高亮", "Ctrl+Shift+H"},
    {FORMULA_INLINE, "内联公式", "Ctrl+M"},
    {SUBSCRIPT, "下标", NULL}, {SUPERSCRIPT, "上标", NULL},
    {COMMENT, "注释", NULL}, {0},
    {LINK, "超链接", "Ctrl+K"}, {LINK_REMOVE, "链接操作", "›"},
    {IMAGE, "图像", "Ctrl+Shift+I"},
    {IMAGE_SIZE, "缩放图片", "›"}, {0},
    {CLEAR_STYLE, "清除样式", "Ctrl+\\"}
};
static const MenuItem view_items[] = {
    {TOGGLE_SIDE, "显示 / 隐藏侧边栏", "Ctrl+Shift+L"},
    {UNAVAILABLE, "大纲", "Ctrl+Shift+1"},
    {UNAVAILABLE, "文档列表", "Ctrl+Shift+2"},
    {UNAVAILABLE, "文件树", "Ctrl+Shift+3"},
    {UNAVAILABLE, "反向链接", "Ctrl+Shift+4"},
    {UNAVAILABLE, "在文件夹中查找", "Ctrl+Shift+F"}, {0},
    {UNAVAILABLE, "命令面板…", "Ctrl+Shift+P"}, {0},
    {TOGGLE_SOURCE, "源代码模式", "Ctrl+/"},
    {TOGGLE_SPLIT, "分栏预览", "Ctrl+Alt+/"}, {0},
    {STATUS_FOCUS, "专注模式", "F8"},
    {VIEW_READ_ONLY, "只读模式", "F9"},
    {UNAVAILABLE, "禅模式", "Ctrl+Shift+Enter"}, {0},
    {UNAVAILABLE, "折叠所有代码块", NULL},
    {UNAVAILABLE, "展开所有代码块", NULL}, {0},
    {UNAVAILABLE, "思维导图", "Ctrl+Alt+M"},
    {UNAVAILABLE, "演示模式", "F5"},
    {VIEW_WORD_COUNT, "字数统计…", NULL}, {0},
    {VIEW_TOOLBAR, "工具栏", NULL},
    {VIEW_STATUSBAR, "显示状态栏", NULL},
    {UNAVAILABLE, "悬浮大纲", NULL},
    {UNAVAILABLE, "垂直标签页", NULL},
    {UNAVAILABLE, "标题自动编号", NULL}, {0},
    {VIEW_FULLSCREEN, "切换全屏", "F11"},
    {UNAVAILABLE, "保持窗口在最前端", NULL}, {0},
    {UNAVAILABLE, "实际大小", "Ctrl+Shift+0"}, {0},
    {VIEW_NEXT_TAB, "下一个标签页", "Ctrl+Tab"},
    {VIEW_PREVIOUS_TAB, "上一个标签页", "Ctrl+Shift+Tab"}, {0},
    {UNAVAILABLE, "开发者工具", "F12"}
};
static const MenuItem help_items[] = {{ABOUT, "关于 Verse", NULL}};
static const MenuItem export_items[] = {
    {EXPORT_MARKDOWN, "Markdown", NULL},
    {UNAVAILABLE, "HTML", NULL},
    {UNAVAILABLE, "纯文本", NULL}
};
static const MenuItem copy_items[] = {
    {COPY, "复制为 Markdown", NULL},
    {UNAVAILABLE, "复制为纯文本", NULL}
};
static const MenuItem selection_items[] = {
    {SELECT_ALL, "全选", "Ctrl+A"},
    {UNAVAILABLE, "选择当前行", NULL},
    {UNAVAILABLE, "选择当前段落", NULL}
};
static const MenuItem delete_items[] = {
    {DELETE_SELECTION, "删除选择", NULL},
    {UNAVAILABLE, "删除当前行", NULL}
};
static const MenuItem line_ending_items[] = {
    {LINE_ENDING, "切换 LF / CRLF", NULL},
    {UNAVAILABLE, "LF", NULL},
    {UNAVAILABLE, "CRLF", NULL}
};

static const struct {
    const char *name;
    const MenuItem *items;
    int count;
} categories[] = {
    {"文件", ITEMS(file_items)}, {"编辑", ITEMS(edit_items)},
    {"段落", ITEMS(paragraph_items)}, {"格式", ITEMS(format_items)},
    {"视图", ITEMS(view_items)}, {"主题", NULL, 0},
    {"帮助", ITEMS(help_items)}
};

#endif
