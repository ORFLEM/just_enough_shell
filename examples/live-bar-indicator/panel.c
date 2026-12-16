#include "jes-native-panel.h"
#include <string.h>

ptrdiff_t jes_isolated_panel_v1(const char *request, char *out, size_t capacity) {
    (void)request;
    static const char message[] =
        "{\"rows\":[{\"text\":\"Live bar indicator demo\"},"
        "{\"text\":\"This is the widget's own Jwindow tab, not a command.\"}]}";
    if (sizeof message - 1 > capacity) return -1;
    memcpy(out, message, sizeof message-1);
    return sizeof message-1;
}
