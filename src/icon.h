/* PS5 File Type - the icon in the PS5's Media bar. GPLv3 or later. */
#pragma once
enum { ICON_NOT_HERE, ICON_MISSING, ICON_THERE };
int icon_state(void);                         /* quick; ICON_NOT_HERE = no app folder, so no icon can be added */
const char *icon_add(void);                   /* NULL = added; else why not. Takes about 8 seconds, at most 80 */
